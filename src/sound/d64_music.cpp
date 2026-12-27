/*
** d64_music.cpp
**
** [UCZDoom] DOOM 64 music: instruments and loops.
**
**---------------------------------------------------------------------------
**
** Copyright 2026 UCZDoom Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** The Kex engine gives the MIDI songs of DOOM 64 to FMOD with the instruments
** of DOOMSND.DLS, and tells it where they loop (140193cf0, see
** docs/doom64/kex/kex-notes.md, "Son et musique"). Here FluidSynth plays them
** with the same file, whatever synthesizer the player chose for other games.
**
** The songs are not General MIDI and hold marks of their own for their loop,
** which ZMusic does not know. They are therefore rewritten in memory before
** they are played: one track, the same events at the same ticks, and the loop
** as the EMIDI controllers 118 and 119, which ZMusic follows.
**
*/

#include <algorithm>
#include <math.h>
#include "d64_music.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "cmdlib.h"
#include "filesystem.h"
#include "gi.h"
#include "m_crc32.h"
#include "printf.h"
#include "s_music.h"
#include "zstring.h"

static FString MusicBank;

// The instruments and the loops of the Kex engine, or the music settings of UZDoom.
CUSTOM_CVAR(Bool, d64_musicdls, true, CVAR_ARCHIVE | CVAR_NOINITCALL)
{
	// Start the song again, as a change of MIDI device does.
	if (gameinfo.flags & GI_DOOM64) S_MIDIDeviceChanged(0);
}

void D64_SetMusicBank(const char *path)
{
	MusicBank = path;
}

namespace
{

enum
{
	META_EndOfTrack = 0x2F,
	META_Tempo = 0x51,

	CTRL_BankMSB = 0,
	CTRL_DataMSB = 6,
	CTRL_Volume = 7,
	CTRL_Pan = 10,
	CTRL_BankLSB = 32,
	CTRL_DataLSB = 38,
	CTRL_FirstRPN = 96,			// 96 to 101: data increment, decrement, and the choice of a parameter
	CTRL_LastRPN = 101,
	CTRL_FirstEMIDI = 110,		// 110 to 119: ZMusic reads them as EMIDI commands, FMOD does not
	CTRL_LoopBegin = 118,
	CTRL_LoopEnd = 119,
	CTRL_LastEMIDI = 119,
	CTRL_ResetControllers = 121,
	CTRL_AllNotesOff = 123,
};

struct FSongEvent
{
	uint32_t Tick;
	uint8_t Status, Data1, Data2;
};

struct FSongTempo
{
	uint32_t Tick, MicroSeconds;	// per quarter note
};

struct FSong
{
	int Division = 0;
	uint32_t EndTick = 0;			// last event of the longest track
	TArray<FSongEvent> Events;		// in the order they are played
	TArray<FSongTempo> Tempos;

	bool Read(const uint8_t *data, size_t size);
	double TickToMs(double tick) const;
	double MsToTick(double ms) const;
};

struct FSongLoop
{
	bool Marked;					// by the marks of the song; otherwise the whole song
	uint32_t Start, End;
};

// Reads bytes and never goes past the end: zeros from there.
struct FSongBytes
{
	const uint8_t *Data;
	size_t Size, Pos;

	uint8_t Byte()
	{
		const uint8_t b = Pos < Size ? Data[Pos] : 0;
		Pos++;
		return b;
	}

	void Skip(uint32_t bytes)
	{
		Pos += bytes;
	}

	uint32_t Number(int bytes)
	{
		uint32_t v = 0;
		while (bytes-- > 0) v = (v << 8) | Byte();
		return v;
	}

	uint32_t VarLen()
	{
		uint32_t v = 0;
		for (int i = 0; i < 4; i++)
		{
			const uint8_t b = Byte();
			v = (v << 7) | (b & 127);
			if (!(b & 128)) break;
		}
		return v;
	}
};

}

//==========================================================================
//
// FSong :: Read
//
// Reads a standard MIDI file of format 0 or 1: notes, controllers and tempo.
//
//==========================================================================

bool FSong::Read(const uint8_t *data, size_t size)
{
	if (size < 14 || memcmp(data, "MThd", 4)) return false;

	FSongBytes in = { data, size, 8 };
	const uint32_t format = in.Number(2);
	uint32_t tracks = in.Number(2);
	Division = in.Number(2);
	if (format > 1 || Division == 0 || Division >= 0x8000) return false;

	FSongBytes head = { data, size, 4 };
	in.Pos = 8 + head.Number(4);
	while (tracks > 0 && in.Pos + 8 <= size)
	{
		const bool istrack = !memcmp(data + in.Pos, "MTrk", 4);
		in.Pos += 4;
		const uint32_t length = in.Number(4);
		const size_t next = std::min(size, in.Pos + length);
		if (istrack)
		{
			tracks--;
			FSongBytes tr = { data, next, in.Pos };
			uint32_t tick = 0;
			uint8_t running = 0;
			while (tr.Pos < tr.Size)
			{
				tick += tr.VarLen();
				if (tr.Pos >= tr.Size) break;
				EndTick = std::max(EndTick, tick);
				const uint8_t status = (data[tr.Pos] & 128) ? tr.Byte() : running;
				if (status < 0xF0) running = status;

				if (status == 0xFF)
				{
					const uint8_t type = tr.Byte();
					const uint32_t len = tr.VarLen();
					if (type == META_EndOfTrack) break;
					if (type == META_Tempo && len == 3)
					{
						FSongBytes t = tr;
						Tempos.Push({ tick, t.Number(3) });
					}
					tr.Skip(len);
				}
				else if (status >= 0xF0)
				{
					tr.Skip(tr.VarLen());		// system exclusive messages: none in DOOM 64
				}
				else if (status >= 0x80)
				{
					FSongEvent ev = { tick, status, tr.Byte(), 0 };
					if ((status & 0xF0) != 0xC0 && (status & 0xF0) != 0xD0) ev.Data2 = tr.Byte();
					const bool emidi = (status & 0xF0) == 0xB0 && ev.Data1 >= CTRL_FirstEMIDI && ev.Data1 <= CTRL_LastEMIDI;
					if (!emidi) Events.Push(ev);
				}
				else break;		// data without a status: not a MIDI file
			}
		}
		in.Pos = next;
	}

	// Same tick: the order of the tracks.
	std::stable_sort(Events.begin(), Events.end(), [](const FSongEvent &a, const FSongEvent &b) { return a.Tick < b.Tick; });
	std::stable_sort(Tempos.begin(), Tempos.end(), [](const FSongTempo &a, const FSongTempo &b) { return a.Tick < b.Tick; });
	return Events.Size() > 0;
}

double FSong::TickToMs(double tick) const
{
	double ms = 0, last = 0, tempo = 500000;
	for (auto &t : Tempos)
	{
		if (t.Tick >= tick) break;
		ms += (t.Tick - last) * tempo;
		last = t.Tick;
		tempo = t.MicroSeconds;
	}
	return (ms + (tick - last) * tempo) / (1000. * Division);
}

double FSong::MsToTick(double ms) const
{
	double left = ms * 1000. * Division, last = 0, tempo = 500000;
	for (auto &t : Tempos)
	{
		const double part = (t.Tick - last) * tempo;
		if (part > left) break;
		left -= part;
		last = t.Tick;
		tempo = t.MicroSeconds;
	}
	return tempo > 0 ? last + left / tempo : last;
}

//==========================================================================
//
// FindLoop
//
// Where the Kex engine loops a song (140193cf0): from the latest of the marks
// FF 7F 02 00 23 to the latest of the marks FF 7F 04 00 20 of its tracks.
// Otherwise the whole song, when a mark is missing or not in order.
//
// It looks for them in its own way, kept here because it shows: it reads the
// data of an unknown FF 7F as if it was events, as well as the last byte of
// FF 54, FF 58 and FF 59, and does not know the running status. Songs with
// these get ticks which are far too late, and FMOD plays them whole: that is
// why MUSTITLE goes on to its very end although it has marks.
//
//==========================================================================

static FSongLoop FindLoop(const FSong &song, const uint8_t *data, size_t size)
{
	// FMOD starts a whole song again 85 ms after its last event (4096 samples at 48 kHz), as measured.
	const double length = song.TickToMs(song.EndTick) + 4096 / 48.;
	const FSongLoop whole = { false, 0, (uint32_t)lround(song.MsToTick(length)) };

	uint32_t start = 0, end = 0, longest = 0;
	uint32_t tempo = 480000;		// the last one read counts for the whole song

	FSongBytes in = { data, size, 10 };
	const int tracks = (int16_t)in.Number(2);
	in.Pos = 14;
	for (int i = 0; i < tracks && in.Pos < size; i++)
	{
		in.Skip(4);
		const uint32_t bytes = in.Number(4);
		const size_t next = in.Pos + bytes;
		uint32_t tick = 0;
		while (in.Pos < next && in.Pos < size)
		{
			tick += in.VarLen();
			const uint8_t ev = in.Byte();
			if (ev == 0) continue;
			if (ev == 0xF0) return whole;
			if (ev != 0xFF)
			{
				const int kind = ev >> 4;
				in.Skip((kind == 8 || kind == 9 || kind == 11 || kind == 13 || kind == 14) ? 2 : 1);
				continue;
			}

			const uint8_t type = in.Byte();
			if (type == META_EndOfTrack)
			{
				longest = std::max(longest, tick);
				break;
			}
			if (type >= 2 && type <= 7) in.Skip(in.Byte());
			else if (type == 0x20 || type == 0x59) in.Skip(2);
			else if (type == 0x54) in.Skip(5);
			else if (type == 0x58) in.Skip(4);
			else if (type == META_Tempo)
			{
				if (in.Byte() == 3) tempo = in.Number(3);
			}
			else if (type == 0x7F)
			{
				in.Skip(1);
				if (in.Byte() != 0) continue;
				const uint8_t mark = in.Byte();
				if (mark == 0x23) start = std::max(start, tick);
				else if (mark == 0x20)
				{
					end = std::max(end, tick);
					in.Skip(2);
				}
			}
		}
		// Past the end of the track, it goes as far again.
		in.Pos = in.Pos > next ? in.Pos + (in.Pos - next) : next;
	}

	// The marks become milliseconds, which FMOD refuses past the end of the song.
	const double ms = tempo / (1000. * song.Division);
	if (end <= start || tempo == 0) return whole;
	if (longest * ms > length || end * ms > length) return whole;
	return { true, (uint32_t)lround(song.MsToTick(start * ms)), (uint32_t)lround(song.MsToTick(end * ms)) };
}

//==========================================================================
//
// WriteSong
//
// The song as one track with its loop. When it goes back, the notes stop and
// the channels get what they had there the first time, as when a player seeks
// in a song: the second pass sounds like the first one.
//
//==========================================================================

namespace
{

struct FSongChannel
{
	bool Used = false;
	int Program = -1, Bend = -1, Pressure = -1;
	int Control[128];

	FSongChannel()
	{
		for (int &c : Control) c = -1;
	}

	void Follow(const FSongEvent &ev)
	{
		Used = true;
		switch (ev.Status & 0xF0)
		{
		case 0xB0: if (ev.Data1 < 128) Control[ev.Data1] = ev.Data2; break;
		case 0xC0: Program = ev.Data1; break;
		case 0xD0: Pressure = ev.Data1; break;
		case 0xE0: Bend = ev.Data1 | (ev.Data2 << 8); break;
		}
	}
};

struct FSongWriter
{
	TArray<uint8_t> &Out;
	uint32_t Last = 0;

	void Number(uint32_t v, int bytes)
	{
		while (bytes-- > 0) Out.Push(uint8_t(v >> (bytes * 8)));
	}

	void Time(uint32_t tick)
	{
		const uint32_t delta = tick - Last;
		Last = tick;
		for (int shift = 21; shift > 0; shift -= 7)
		{
			if (delta >> shift) Out.Push(uint8_t((delta >> shift) | 128));
		}
		Out.Push(uint8_t(delta & 127));
	}

	void Event(uint32_t tick, int status, int data1, int data2 = 0)
	{
		Time(tick);
		Out.Push(uint8_t(status));
		Out.Push(uint8_t(data1));
		if ((status & 0xF0) != 0xC0 && (status & 0xF0) != 0xD0) Out.Push(uint8_t(data2));
	}

	void Tempo(uint32_t tick, uint32_t tempo)
	{
		Time(tick);
		Number(0xFF5103, 3);
		Number(tempo, 3);
	}
};

}

static void WriteSong(const FSong &song, const FSongLoop &loop, TArray<uint8_t> &out)
{
	FSongWriter w = { out };
	w.Number(0x4D546864, 4);		// MThd
	w.Number(6, 4);
	w.Number(0, 2);
	w.Number(1, 2);
	w.Number(song.Division, 2);
	w.Number(0x4D54726B, 4);		// MTrk
	w.Number(0, 4);					// filled in at the end
	const unsigned int trackstart = out.Size();

	FSongChannel now[16], atstart[16];
	uint32_t tempo = 500000, tempoatstart = 500000;
	bool started = false;
	unsigned int t = 0;

	auto start = [&]()
	{
		started = true;
		for (int c = 0; c < 16; c++) atstart[c] = now[c];
		tempoatstart = tempo;
		w.Event(loop.Start, 0xB0, CTRL_LoopBegin, 0);
	};
	auto tempos = [&](uint32_t tick)
	{
		for (; t < song.Tempos.Size() && song.Tempos[t].Tick <= tick && song.Tempos[t].Tick < loop.End; t++)
		{
			// A tempo at the very start of the song stays before the loop: ZMusic reads it first.
			const uint32_t at = song.Tempos[t].Tick;
			if (!started && at >= loop.Start && at > 0) start();
			tempo = song.Tempos[t].MicroSeconds;
			w.Tempo(at, tempo);
		}
	};

	for (auto &ev : song.Events)
	{
		if (ev.Tick >= loop.End) break;
		tempos(ev.Tick);
		if (!started && ev.Tick >= loop.Start) start();
		now[ev.Status & 15].Follow(ev);
		w.Event(ev.Tick, ev.Status, ev.Data1, ev.Data2);
	}
	tempos(loop.End);
	if (!started) start();

	for (int c = 0; c < 16; c++)
	{
		if (!now[c].Used) continue;
		w.Event(loop.End, 0xB0 | c, CTRL_AllNotesOff);
		w.Event(loop.End, 0xB0 | c, CTRL_ResetControllers);
	}
	for (int c = 0; c < 16; c++)
	{
		const FSongChannel &was = atstart[c], &is = now[c];
		if (!is.Used) continue;

		// What the reset leaves alone goes back to its default when the song had not set it yet.
		auto back = [&](int control, int def)
		{
			const int v = was.Control[control] >= 0 ? was.Control[control] : is.Control[control] >= 0 ? def : -1;
			if (v >= 0) w.Event(loop.End, 0xB0 | c, control, v);
		};
		back(CTRL_BankMSB, 0);
		back(CTRL_BankLSB, 0);
		if (was.Program >= 0 || is.Program >= 0) w.Event(loop.End, 0xC0 | c, std::max(was.Program, 0));
		back(CTRL_Volume, 100);
		back(CTRL_Pan, 64);
		for (int i = 1; i < CTRL_FirstEMIDI; i++)
		{
			if (i == CTRL_Volume || i == CTRL_Pan || i == CTRL_BankLSB || i == CTRL_DataMSB || i == CTRL_DataLSB) continue;
			if (i >= CTRL_FirstRPN && i <= CTRL_LastRPN) continue;
			if (was.Control[i] >= 0) w.Event(loop.End, 0xB0 | c, i, was.Control[i]);
		}
		if (was.Pressure >= 0) w.Event(loop.End, 0xD0 | c, was.Pressure);
		if (was.Bend >= 0) w.Event(loop.End, 0xE0 | c, was.Bend & 127, was.Bend >> 8);
	}
	if (tempo != tempoatstart) w.Tempo(loop.End, tempoatstart);
	w.Event(loop.End, 0xB0, CTRL_LoopEnd, 127);
	w.Time(loop.End);
	w.Number(0xFF2F00, 3);

	const uint32_t length = out.Size() - trackstart;
	for (int i = 0; i < 4; i++) out[trackstart - 4 + i] = uint8_t(length >> (24 - 8 * i));
}

//==========================================================================
//
// D64_PrepareSong
//
//==========================================================================

bool D64_PrepareSong(const uint8_t *data, size_t size, MidiDeviceSetting &device, TArray<uint8_t> &song)
{
	if (!(gameinfo.flags & GI_DOOM64) || !d64_musicdls || MusicBank.IsEmpty()) return false;
	if (size < 14 || memcmp(data, "MThd", 4)) return false;		// OGG and others: as they are
	if (!FileExists(MusicBank)) return false;

	device.device = MDEV_FLUIDSYNTH;
	device.args = MusicBank;

	FSong read;
	if (read.Read(data, size)) WriteSong(read, FindLoop(read, data, size), song);
	return true;
}

//==========================================================================
//
// CCMD d64_songs
//
// Where songs loop. No name: the one which plays.
//
//==========================================================================

CCMD(d64_songs)
{
	if (MusicBank.IsNotEmpty()) Printf("Instruments: %s%s\n", MusicBank.GetChars(), d64_musicdls ? "" : " (off)");

	for (int i = argv.argc() > 1 ? 1 : 0; i < argv.argc(); i++)
	{
		const char *name = i > 0 ? argv[i] : mus_playing.name.GetChars();
		const int lump = mus_cb.FindMusic(name);
		if (lump < 0)
		{
			Printf("%s: no such song\n", name);
			continue;
		}
		auto data = fileSystem.ReadFile(lump);
		FSong song;
		if (!song.Read(data.bytes(), data.size()))
		{
			Printf("%s: not a MIDI song\n", name);
			continue;
		}
		const FSongLoop loop = FindLoop(song, data.bytes(), data.size());
		TArray<uint8_t> out;
		WriteSong(song, loop, out);
		Printf("%s: %u events, ticks %u to %u, %.3f to %.3f s, %s, %u bytes, crc %08x\n", name, song.Events.Size(), loop.Start, loop.End,
			song.TickToMs(loop.Start) / 1000., song.TickToMs(loop.End) / 1000., loop.Marked ? "loop of the song" : "whole song", out.Size(),
			CalcCRC32(out.Data(), out.Size()));
	}
}
