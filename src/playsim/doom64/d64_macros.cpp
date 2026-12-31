/*
** d64_macros.cpp
**
** [UCZDoom] DOOM 64 macros: the scripts of the DOOM 64 maps.
**
** A macro is a list of line specials (MACROS lump of a map) grouped in
** batches. A line whose special is 256 + n starts macro n; one macro runs at
** a time. Each tic, once the thinkers are done, the macro runs its records in
** order; when the batch changes, it waits for the thinker made by the last
** special of the batch (a door, a floor, a delay...), or goes on in the same
** tic if that special made none. Triggers on touch and on death whose line
** did nothing wait in a queue of 4, run when a macro ends.
**
** Behaviour of the Kex engine (docs/doom64/kex/kex-notes.md, "Specials,
** macros et lumières"), which is that of DOOM64-RE (p_macros.c). Written for
** UZDoom: no code is copied.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
*/

#include "doomdef.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_lnspec.h"
#include "actor.h"
#include "d_player.h"
#include "g_levellocals.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "printf.h"
#include "serializer_doom.h"
#include "serialize_obj.h"

#include "d64_defs.h"
#include "d64_specials.h"
#include "d64_macros.h"

// Prints each macro record as it runs (tests).
CVAR(Bool, d64_debugmacros, false, 0)

// The macro integer (special 204) is a global of the Kex engine: never reset,
// kept from one map to the next, saved with the macros of a map.
static int D64MacroInteger;

//==========================================================================
//
// DDoom64Macros: the macro engine of a map, kept as a thinker so that it is
// saved with the map (like UZDoom's ACS thinker). It does nothing in the
// thinker loop: D64_RunMacros runs it after the thinkers and the late
// actions of the tic, as the Kex engine.
//
//==========================================================================

class DDoom64Macros : public DThinker
{
	DECLARE_CLASS(DDoom64Macros, DThinker)
	HAS_OBJECT_POINTERS
public:
	static const int DEFAULT_STAT = STAT_SCRIPTS;
	enum { QUEUESIZE = 4 };

	void Construct() {}
	void Serialize(FSerializer &arc) override;
	void Tick() override {}

	bool Start(line_t *line, AActor *activator, int index);
	void Run();
	bool Suspend();
	bool Restart(int tag);
	void Queue(AActor *activator, int tag);

	const FDoom64MacroRecord *Record(int index) const;
	int MacroCount() const { return Level->Doom64MacroStarts.Size(); }
	FDoom64MacroRecord *First(int macro) const
	{
		return (unsigned)macro < Level->Doom64MacroStarts.Size() ? &Level->Doom64MacroRecords[Level->Doom64MacroStarts[macro]] : nullptr;
	}

	int m_Macro = -1;					// running macro, -1 for none
	int m_Record = 0;					// next record of the running macro
	int m_RestartRecord = 0;			// where special 246 goes back to
	int m_Counter = 0;					// passes left for special 246 (negative: endless)
	TObjPtr<AActor*> m_Activator;		// activator of the running macro
	line_t *m_Line = nullptr;			// line that started it
	uint32_t m_LineFlags = 0;			// DOOM 64 flags of that line when it started (the Kex engine copies the line)
	TObjPtr<DThinker*> m_Wait;			// thinker the macro waits for
	TObjPtr<DThinker*> m_LastThinker;	// last DOOM 64 thinker created (not saved: used within one record)
	unsigned m_ThinkerCount = 0;		// DOOM 64 thinkers created so far (idem)
	TObjPtr<AActor*> m_QueueActivator[QUEUESIZE];
	int m_QueueTag[QUEUESIZE] = {};
	int m_QueueWrite = 0;
	int m_QueueRead = 0;
	bool m_QueueFull = false;			// the last trigger filled the last place (the Kex engine then sees an empty queue)
};

IMPLEMENT_CLASS(DDoom64Macros, false, true)

IMPLEMENT_POINTERS_START(DDoom64Macros)
	IMPLEMENT_POINTER(m_Activator)
	IMPLEMENT_POINTER(m_Wait)
	IMPLEMENT_POINTER(m_LastThinker)
	IMPLEMENT_POINTER(m_QueueActivator[0])
	IMPLEMENT_POINTER(m_QueueActivator[1])
	IMPLEMENT_POINTER(m_QueueActivator[2])
	IMPLEMENT_POINTER(m_QueueActivator[3])
IMPLEMENT_POINTERS_END

//==========================================================================
//
// Serialize: the state of the Kex engine's save (14016f460), and the first
// batch of each macro (changed by specials 250 and 251, and set to 0 when a
// macro is used up). The records themselves come with the map.
//
//==========================================================================

void DDoom64Macros::Serialize(FSerializer &arc)
{
	Super::Serialize(arc);
	arc("macro", m_Macro)
		("record", m_Record)
		("restartrecord", m_RestartRecord)
		("counter", m_Counter)
		("macrointeger", D64MacroInteger)
		("activator", m_Activator)
		("line", m_Line)
		("lineflags", m_LineFlags)
		("wait", m_Wait)
		("queuewrite", m_QueueWrite)
		("queueread", m_QueueRead)
		("queuefull", m_QueueFull);
	arc.Array("queueactivators", m_QueueActivator, QUEUESIZE);
	arc.Array("queuetags", m_QueueTag, QUEUESIZE);

	TArray<int> first;
	if (arc.isWriting())
	{
		for (int i = 0; i < MacroCount(); i++) first.Push(First(i)->batch);
	}
	arc("firstbatches", first);
	if (arc.isReading())
	{
		for (int i = 0; i < MacroCount() && i < (int)first.Size(); i++) First(i)->batch = first[i];
	}
}

const FDoom64MacroRecord *DDoom64Macros::Record(int index) const
{
	static const FDoom64MacroRecord end = {};
	return (unsigned)index < Level->Doom64MacroRecords.Size() ? &Level->Doom64MacroRecords[index] : &end;
}

//==========================================================================
//
// Start (Kex engine: in 14017a910)
//
// Nothing while a macro runs (the line did nothing: a trigger then waits in
// the queue), nor for a macro the map does not have (the Kex engine shows
// nothing; the message stays in the console here). A macro whose first
// batch is below 1 is disabled (250 / 251)
// or used up (0, and then the line loses its special). Starting counts as
// done: the line's switch turns and its special is cleared unless it
// repeats, by the caller.
//
//==========================================================================

bool DDoom64Macros::Start(line_t *line, AActor *activator, int index)
{
	if (m_Macro >= 0) return false;

	FDoom64MacroRecord *first = First(index);
	if (first == nullptr)
	{
		Printf(PRINT_NONOTIFY, "DOOM 64: line %d starts macro %d, but the map has %d.\n", line != nullptr ? line->Index() : -1, index, MacroCount());
		return false;
	}
	if (first->batch < 1)
	{
		if (first->batch == 0 && line != nullptr) line->special = 0;
		return false;
	}

	m_Macro = index;
	m_Record = Level->Doom64MacroStarts[index];
	m_Wait = nullptr;
	m_Activator = activator;
	m_Line = line;
	const unsigned linenum = line != nullptr ? line->Index() : ~0u;
	m_LineFlags = linenum < Level->Doom64LineFlags.Size() ? Level->Doom64LineFlags[linenum] : 0;
	if (d64_debugmacros) Printf("D64MACRO tic %d: macro %d starts (line %d)\n", Level->maptime, index, line != nullptr ? line->Index() : -1);
	return true;
}

//==========================================================================
//
// Run (Kex engine 14017f4c0, after the thinkers and P_UpdateSpecials)
//
//==========================================================================

void DDoom64Macros::Run()
{
	if (m_Macro < 0 || m_Wait != nullptr) return;

	// Without an activator, the first player's thing (it keeps it).
	if (m_Activator == nullptr && Level->PlayerInGame(0)) m_Activator = Level->Players[0]->mo;

	int batch = Record(m_Record)->batch;
	while (batch != 0)
	{
		const unsigned thinkers = m_ThinkerCount;
		const FDoom64MacroRecord rec = *Record(m_Record++);
		if (d64_debugmacros) Printf("D64MACRO tic %d: macro %d batch %d special %d tag %d\n", Level->maptime, m_Macro, rec.batch, rec.special, rec.tag);
		D64_RunMacroRecord(Level, m_Line, m_LineFlags, m_Activator, rec.special, rec.tag);
		if (m_Macro < 0) return;	// special 248 ended the macro

		const int next = Record(m_Record)->batch;
		if (next == batch) continue;
		if (next == 0)
		{
			Suspend();
			return;
		}
		if (thinkers != m_ThinkerCount)
		{
			// The last special of the batch made a thinker: wait until it is gone.
			m_Wait = m_LastThinker;
			if (d64_debugmacros) Printf("D64MACRO tic %d: macro %d waits for %s\n", Level->maptime, m_Macro, m_Wait != nullptr ? m_Wait->GetClass()->TypeName.GetChars() : "nothing");
			if (m_Wait != nullptr) return;
		}
		batch = next;
	}
}

//==========================================================================
//
// Suspend (Kex engine 140160cb0): the end of a macro, or special 248.
// Unless the line that started it repeats, the macro is used up and the
// line loses its special. Then one trigger of the queue is run.
//
//==========================================================================

bool DDoom64Macros::Suspend()
{
	if (m_Macro < 0) return false;
	if (d64_debugmacros) Printf("D64MACRO tic %d: macro %d ends\n", Level->maptime, m_Macro);

	const int macro = m_Macro;
	m_Macro = -1;
	m_Wait = nullptr;
	m_Counter = 0;
	m_Activator = nullptr;

	// The line's special word now (special 230 may have changed it), as a signed 16-bit value.
	const int word = m_Line != nullptr && m_Line->special == Doom64_Special ? m_Line->args[0] : 0;
	if (!(word & D64_SPECIAL_REPEAT))
	{
		if (m_Line != nullptr) m_Line->special = 0;
		First(macro)->batch = 0;
	}

	if (m_QueueRead != m_QueueWrite || m_QueueFull)
	{
		m_QueueFull = false;
		AActor *activator = m_QueueActivator[m_QueueRead];
		const int tag = m_QueueTag[m_QueueRead];
		m_QueueActivator[m_QueueRead] = nullptr;
		m_QueueRead = (m_QueueRead + 1) & (QUEUESIZE - 1);
		if (d64_debugmacros) Printf("D64MACRO tic %d: queued trigger %d runs\n", Level->maptime, tag);
		D64_ActivateLineByTag(Level, tag, activator);
	}
	return true;
}

//==========================================================================
//
// Restart: special 246 (Kex engine 14017a910, as DOOM64-RE P_RestartMacro)
//
// The first time, the macro goes back to its first record whose batch is
// the macro integer, 'tag' times (negative: endlessly); each next time, the
// counter goes down, and the macro goes on past the 246 when it reaches 0.
// Never counts as done.
//
//==========================================================================

bool DDoom64Macros::Restart(int tag)
{
	if (m_Macro < 0) return false;

	if (m_Counter == 0)
	{
		int rec = Level->Doom64MacroStarts[m_Macro];
		while (Record(rec)->batch != 0 && Record(rec)->batch != D64MacroInteger) rec++;
		if (Record(rec)->batch != 0 && tag != 0)
		{
			m_Counter = tag;
			m_Record = m_RestartRecord = rec;
		}
		return false;
	}
	if (m_Counter > 0 && --m_Counter == 0) return false;
	m_Record = m_RestartRecord;
	return false;
}

//==========================================================================
//
// Queue (Kex engine 14015a450): 4 places in a ring. Nothing checks for room:
// a fifth trigger leaves only itself in the queue, as in the Kex engine.
//
// One difference, on purpose: in the Kex engine (and DOOM64-RE), a queue with
// all its places taken looks empty, so 4, 8, 12 or 16 triggers in a row are
// all lost. In MAP28, that many monsters crushed by the last gate would leave
// the game without its Mother Demon. Here such a queue is full.
//
//==========================================================================

void DDoom64Macros::Queue(AActor *activator, int tag)
{
	if (d64_debugmacros) Printf("D64MACRO tic %d: trigger %d waits in the queue\n", Level->maptime, tag);
	m_QueueActivator[m_QueueWrite] = activator;
	m_QueueTag[m_QueueWrite] = tag;
	m_QueueWrite = (m_QueueWrite + 1) & (QUEUESIZE - 1);
	m_QueueFull = m_QueueWrite == m_QueueRead;
}

//==========================================================================
//
// Access from the rest of the engine
//
//==========================================================================

static DDoom64Macros *D64_GetMacros(FLevelLocals *Level)
{
	if (Level == nullptr || Level->maptype != MAPTYPE_DOOM64) return nullptr;
	auto it = Level->GetThinkerIterator<DDoom64Macros>(NAME_None, STAT_SCRIPTS);
	return it.Next();
}

void D64_InitMacros(FLevelLocals *Level)
{
	Level->CreateThinker<DDoom64Macros>();
}

bool D64_StartMacro(FLevelLocals *Level, line_t *line, AActor *activator, int index)
{
	auto macros = D64_GetMacros(Level);
	return macros != nullptr && macros->Start(line, activator, index);
}

void D64_RunMacros(FLevelLocals *Level)
{
	if (auto macros = D64_GetMacros(Level)) macros->Run();
}

bool D64_SetMacroInteger(int value)
{
	D64MacroInteger = value;
	return true;
}

int D64_MacroInteger()
{
	return D64MacroInteger;
}

bool D64_RestartMacro(FLevelLocals *Level, int tag)
{
	auto macros = D64_GetMacros(Level);
	return macros != nullptr && macros->Restart(tag);
}

bool D64_SuspendMacro(FLevelLocals *Level)
{
	auto macros = D64_GetMacros(Level);
	return macros != nullptr && macros->Suspend();
}

//==========================================================================
//
// Specials 250 and 251 (Kex engine 14017a910, as DOOM64-RE P_ToggleMacros):
// the sign of the first batch of macro 'tag' - 256 enables or disables it.
// Both always count as done.
//
//==========================================================================

bool D64_ToggleMacro(FLevelLocals *Level, int tag, bool on)
{
	auto macros = D64_GetMacros(Level);
	FDoom64MacroRecord *first = macros != nullptr ? macros->First((tag & D64_SPECIAL_NUMBER) - (tag & D64_SPECIAL_MACRO)) : nullptr;
	if (first != nullptr)
	{
		if (on ? first->batch < 0 : first->batch > 0) first->batch = -first->batch;
	}
	return true;
}

void D64_QueueTrigger(FLevelLocals *Level, AActor *activator, int tid)
{
	if (auto macros = D64_GetMacros(Level)) macros->Queue(activator, tid);
}

void D64_NoteThinker(FLevelLocals *Level, DThinker *thinker)
{
	if (auto macros = D64_GetMacros(Level))
	{
		macros->m_LastThinker = thinker;
		macros->m_ThinkerCount++;
	}
}

//==========================================================================
//
// Special 203: a thinker that lasts 'tag' tics (Kex engine 140162170 and
// its thinker 140162130), for the macros to wait.
//
//==========================================================================

class DDoom64Delay : public DThinker
{
	DECLARE_CLASS(DDoom64Delay, DThinker)
public:
	void Construct(int tics)
	{
		m_Tics = tics;
		D64_NoteThinker(Level, this);
	}

	void Serialize(FSerializer &arc) override
	{
		Super::Serialize(arc);
		arc("tics", m_Tics);
	}

	void Tick() override
	{
		if (--m_Tics < 1) Destroy();
	}

	int m_Tics = 0;
};

IMPLEMENT_CLASS(DDoom64Delay, false, false)

bool D64_Delay(FLevelLocals *Level, int tics)
{
	Level->CreateThinker<DDoom64Delay>(tics);
	return true;
}

void D64_StartMap(FLevelLocals *Level)
{
	if (Level->maptype != MAPTYPE_DOOM64 || !Level->PlayerInGame(0)) return;
	for (auto &line : Level->lines)
	{
		if (Level->LineHasId(&line, 999))
		{
			D64_UseSpecialLine(Level, &line, Level->Players[0]->mo);
			return;
		}
	}
}

//==========================================================================
//
// d64_macro: the state of the macros of the map.
//
//==========================================================================

CCMD(d64_macro)
{
	auto macros = D64_GetMacros(primaryLevel);
	if (macros == nullptr)
	{
		Printf("Not a DOOM 64 map.\n");
		return;
	}
	Printf("DOOM 64 macros: %d, %u records; macro integer %d\n", macros->MacroCount(), primaryLevel->Doom64MacroRecords.Size(), D64MacroInteger);
	if (macros->m_Macro < 0)
	{
		Printf("No macro running.\n");
	}
	else
	{
		const DThinker *wait = macros->m_Wait;
		Printf("Macro %d running: next record %d (batch %d), counter %d, waiting for %s\n", macros->m_Macro, macros->m_Record,
			macros->Record(macros->m_Record)->batch, macros->m_Counter, wait != nullptr ? wait->GetClass()->TypeName.GetChars() : "nothing");
	}
	const int places = DDoom64Macros::QUEUESIZE;
	const int queued = macros->m_QueueFull ? places : (macros->m_QueueWrite - macros->m_QueueRead) & (places - 1);
	for (int i = 0; i < queued; i++)
	{
		Printf("Queued trigger: %d\n", macros->m_QueueTag[(macros->m_QueueRead + i) & (places - 1)]);
	}
	if (argv.argc() > 1)
	{
		const int m = (int)strtol(argv[1], nullptr, 10);
		const FDoom64MacroRecord *first = macros->First(m);
		if (first == nullptr) return;
		for (const FDoom64MacroRecord *rec = first; ; rec++)
		{
			Printf("  batch %d tag %d special %d\n", rec->batch, rec->tag, rec->special);
			if (rec->batch == 0 && rec != first) break;
		}
	}
}
