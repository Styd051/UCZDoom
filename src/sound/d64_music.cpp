/*
** d64_music.cpp
**
** [UCZDoom] DOOM 64 music: instruments, loops and level.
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
** Two more differences between FMOD and FluidSynth show from left to right:
** FMOD does not use the place which the bank gives to an instrument, and its
** pan controller follows another curve. Songs without this controller, most of
** them, are thus exactly in the middle.
**
** The Kex engine also softens its 20 ambient songs with a low-pass filter
** (1401933e0): 12 dB per octave above 2500 Hz.
**
*/

#include <algorithm>
#include <math.h>
#include "d64_music.h"
#include "basics.h"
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

// The low-pass filter of the Kex engine on the ambient songs, heard at once.
CVAR(Bool, d64_musicfilter, true, CVAR_ARCHIVE)

// Place of the instruments of the bank, by bank and program, in thousandths (0: middle).
static TMap<uint32_t, double> BankPlaces;

static uint32_t PlaceKey(uint32_t bank, uint32_t program)
{
	return (bank << 7) | program;
}

//==========================================================================
//
// ReadBankPlaces
//
// Looks for the instruments of a DLS file which are not in the middle: a
// connection of their articulation from nothing to the pan.
//
//==========================================================================

static void ReadBankPlaces(const uint8_t *data, size_t pos, size_t end, bool instrument, uint32_t &key)
{
	auto word = [&](size_t at) { return uint32_t(data[at] | (data[at + 1] << 8)); };
	auto dword = [&](size_t at) { return word(at) | (word(at + 2) << 16); };

	while (pos + 8 <= end)
	{
		const size_t size = dword(pos + 4), start = pos + 8;
		if (size > end - start) break;
		auto is = [&](const char *name, size_t at) { return !memcmp(data + at, name, 4); };

		if ((is("RIFF", pos) || is("LIST", pos)) && size >= 4)
		{
			const bool ins = is("ins ", start);
			if (ins || is("DLS ", start) || is("lins", start) || (instrument && (is("lart", start) || is("lar2", start))))
			{
				ReadBankPlaces(data, start + 4, start + size, instrument || ins, key);
			}
		}
		else if (instrument && is("insh", pos) && size >= 12)
		{
			const uint32_t bank = dword(start + 4);		// controller 0 above, controller 32 below
			key = PlaceKey((bank >> 8) & 0x7F, dword(start + 8) & 0x7F);
		}
		else if (instrument && (is("art1", pos) || is("art2", pos)) && size >= 8)
		{
			size_t at = start + dword(start);
			for (uint32_t left = dword(start + 4); left > 0 && at + 12 <= start + size; left--, at += 12)
			{
				// Source and control: none. Destination 4: the pan.
				if (word(at) == 0 && word(at + 2) == 0 && word(at + 4) == 4) BankPlaces[key] = int32_t(dword(at + 8)) / 65536.;
			}
		}
		pos = start + size + (size & 1);
	}
}

void D64_SetMusicBank(const char *path)
{
	MusicBank = path;
	BankPlaces.Clear();

	FileReader file;
	if (*path && file.OpenFile(path))
	{
		auto data = file.Read();
		uint32_t key = 0;
		ReadBankPlaces(data.bytes(), 0, data.size(), false, key);
	}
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
	CTRL_NRPNLSB = 98,
	CTRL_NRPNMSB = 99,
	CTRL_RPNLSB = 100,
	CTRL_RPNMSB = 101,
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

	// Pan controller: FMOD shares the power in proportion, FluidSynth along a quarter of a circle.
	void Pan(uint32_t tick, int channel, int pan)
	{
		const double place = clamp((pan - 64) / 64., -1., 1.);
		const double angle = acos(sqrt((1. - place) / 2.)) / (M_PI / 4.);		// 1: middle
		Event(tick, 0xB0 | channel, CTRL_Pan, clamp((int)lround(64. * angle), 0, 127));
	}

	// Puts the instrument of a channel in the middle: the opposite of its place, as a generator
	// offset (NRPN 120/17 of the SoundFont standard). The parameter chosen by the song is chosen again.
	void Middle(uint32_t tick, int channel, const FSongChannel &now)
	{
		const int program = std::max(now.Program, 0), bank = std::max(now.Control[CTRL_BankMSB], 0);
		const double *place = BankPlaces.CheckKey(PlaceKey(bank, program));
		if (place == nullptr) place = BankPlaces.CheckKey(PlaceKey(0, program));
		const int offset = 8192 - (place != nullptr ? (int)lround(*place) : 0);
		const int status = 0xB0 | channel;
		Event(tick, status, CTRL_NRPNMSB, 120);
		Event(tick, status, CTRL_NRPNLSB, 17);
		Event(tick, status, CTRL_DataLSB, offset & 127);
		Event(tick, status, CTRL_DataMSB, (offset >> 7) & 127);
		Event(tick, status, CTRL_RPNMSB, now.Control[CTRL_RPNMSB] >= 0 ? now.Control[CTRL_RPNMSB] : 127);
		Event(tick, status, CTRL_RPNLSB, now.Control[CTRL_RPNLSB] >= 0 ? now.Control[CTRL_RPNLSB] : 127);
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

		const int c = ev.Status & 15, kind = ev.Status & 0xF0;
		const bool first = !now[c].Used;
		now[c].Follow(ev);
		if (first && kind != 0xC0) w.Middle(ev.Tick, c, now[c]);		// until a program comes, the first one
		if (kind == 0xB0 && ev.Data1 == CTRL_Pan) w.Pan(ev.Tick, c, ev.Data2);
		else w.Event(ev.Tick, ev.Status, ev.Data1, ev.Data2);
		if (kind == 0xC0) w.Middle(ev.Tick, c, now[c]);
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
		w.Middle(loop.End, c, was);
		back(CTRL_Volume, 100);
		if (was.Control[CTRL_Pan] >= 0 || is.Control[CTRL_Pan] >= 0) w.Pan(loop.End, c, was.Control[CTRL_Pan] >= 0 ? was.Control[CTRL_Pan] : 64);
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
// SongIndex
//
// The number of a song for the Kex engine: its place between DM_START and
// DM_END, where the songs of a mod come last and replace those of the same
// name, like its textures (14019bc60). -1 for others.
//
//==========================================================================

static int SongIndex(int song)
{
	TArray<int> songs, ofmod;
	for (int wad = fileSystem.GetMaxIwadNum(); wad < fileSystem.GetNumWads(); wad++)
	{
		bool inside = false;
		const int last = fileSystem.GetLastEntry(wad);
		ofmod.Clear();
		for (int lump = fileSystem.GetFirstEntry(wad); lump <= last; lump++)
		{
			const char *name = fileSystem.GetFileShortName(lump);
			if (!strnicmp(name, "DM_START", 8)) inside = true;
			else if (!strnicmp(name, "DM_END", 8)) inside = false;
			else if (inside) ofmod.Push(lump);
		}
		for (int lump : ofmod)
		{
			for (int i = (int)songs.Size() - 1; i >= 0; i--)
			{
				if (!strnicmp(fileSystem.GetFileShortName(songs[i]), fileSystem.GetFileShortName(lump), 8)) songs.Delete(i);
			}
		}
		songs.Append(ofmod);
	}
	const unsigned int index = songs.Find(song);
	return index < songs.Size() ? (int)index : -1;
}

//==========================================================================
//
// FilterSong
//
// Low-pass of the second order (Butterworth), like the one of FMOD
// (FMOD_DSP_MULTIBAND_EQ_FILTER_LOWPASS_12DB, resonance .707). Runs in the
// thread of the sound; its memory is cleared before a song starts.
//
//==========================================================================

static double FilterMemory[2][2];

static void FilterSong(float *samples, int frames, int channels, int rate)
{
	constexpr double cut = 2500, resonance = 0.707;
	if (rate <= 2 * cut || channels > 2) return;

	const double w = 2 * M_PI * cut / rate, alpha = sin(w) / (2 * resonance), a0 = 1 + alpha;
	const double b = (1 - cos(w)) / (2 * a0), a1 = -2 * cos(w) / a0, a2 = (1 - alpha) / a0;
	for (int c = 0; c < channels; c++)
	{
		double *m = FilterMemory[c];
		float *s = samples + c;
		for (int i = 0; i < frames; i++, s += channels)
		{
			const double in = b * *s, out = in + m[0];
			m[0] = 2 * in - a1 * out + m[1];
			m[1] = in - a2 * out;
			if (d64_musicfilter) *s = (float)out;		// always computed: no click when it is turned on
		}
		for (int i = 0; i < 2; i++) if (fabs(m[i]) < 1e-15) m[i] = 0;
	}
}

// Not MUSFINAL, MUSDONE, MUSINTRO and MUSTITLE (140193cf0).
static bool IsFiltered(int song)
{
	const int index = SongIndex(song);
	return index < 20 || index > 23;
}

//==========================================================================
//
// D64_PrepareSong
//
// Level of the music: the Kex engine gives snd_musicvolume * 0.5 * 1.1 to FMOD
// (1401938f0). The 0.5, which its sounds have too, is the general volume of
// UZDoom, which starts at that value. The 1.1 is left, and for a MIDI song
// what FMOD plays louder than FluidSynth with the same instruments: measured
// on four songs, both volumes of the Kex engine at 1 (MUSAMB01 1.72, MUSFINAL
// 1.67, MUSDONE 1.78, MUSTITLE 1.67).
//
//==========================================================================

static constexpr float LEVEL_Song = 1.1f, LEVEL_Midi = 1.1f * 1.71f;

bool D64_PrepareSong(int lump, const uint8_t *data, size_t size, bool hasdevice, GameSong &song)
{
	if (!(gameinfo.flags & GI_DOOM64)) return false;

	uint32_t start[8];
	const bool midi = size >= sizeof(start) && (memcpy(start, data, sizeof(start)), ZMusic_IdentifyMIDIType(start, sizeof(start)) != MIDI_NOTMIDI);
	song.Volume = midi ? LEVEL_Midi : LEVEL_Song;

	if (hasdevice || !d64_musicdls || MusicBank.IsEmpty()) return false;
	if (size < 14 || memcmp(data, "MThd", 4)) return false;		// OGG and others: as they are
	if (!FileExists(MusicBank)) return false;

	song.Device.device = MDEV_FLUIDSYNTH;
	song.Device.args = MusicBank;
	if (IsFiltered(lump))
	{
		memset(FilterMemory, 0, sizeof(FilterMemory));
		song.Process = FilterSong;
	}

	FSong read;
	if (read.Read(data, size)) WriteSong(read, FindLoop(read, data, size), song.Data);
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
		Printf("%s: %u events, ticks %u to %u, %.3f to %.3f s, %s, %u bytes, crc %08x, number %d%s\n", name, song.Events.Size(), loop.Start, loop.End,
			song.TickToMs(loop.Start) / 1000., song.TickToMs(loop.End) / 1000., loop.Marked ? "loop of the song" : "whole song", out.Size(),
			CalcCRC32(out.Data(), out.Size()), SongIndex(lump), IsFiltered(lump) ? ", filtered" : "");
	}
}
