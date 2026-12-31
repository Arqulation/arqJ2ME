/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// What's playing: tunes, on a two-operator FM synthesizer like the ones phones had, and recorded sound. A tune is
// a list of struct SoundEvent and a recording 16-bit samples, both made by tunes.c and kept in a byte[] in the Java
// heap, held by arq/Sound while it plays. The parts are in PhoneState, in whole numbers, so a state replays exactly.

#include "phone/phone.h"
#include "vm/internal.h"

#include <stdlib.h>

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

enum { BLOCK = SOUND_HZ / SOUND_CLOCK, FULL = 1 << 24, DRUMS = 9, TONE = 128, RELEASED = 2 };

// --- Instruments: the carrier's and the modulator's frequency (halves of the note's), how much the second
// bends the first and itself, and how each rises, falls to a level and dies away (ms, percent)
struct Patch {
	uint8_t carrier, modulator, depth, feedback;
	uint16_t attack, decay; uint8_t sustain; uint16_t release;
	uint16_t attack2, decay2; uint8_t sustain2;
	uint8_t vibrato, loud;
};
static const struct Patch patches[] = {
	/* 0 piano        */ { 2, 2, 60, 10, 2, 1800, 0, 180, 1, 700, 12, 0, 110 },
	/* 1 bright piano */ { 2, 2, 90, 14, 2, 1500, 0, 160, 1, 600, 16, 0, 105 },
	/* 2 e. piano     */ { 2, 28, 26, 0, 2, 1900, 0, 220, 1, 380, 4, 0, 115 },
	/* 3 clavinet     */ { 2, 6, 80, 20, 1, 800, 0, 90, 1, 500, 30, 0, 95 },
	/* 4 bells        */ { 2, 7, 60, 0, 1, 1700, 0, 600, 1, 1200, 10, 0, 100 },
	/* 5 mallets      */ { 2, 8, 44, 0, 1, 420, 0, 160, 1, 120, 0, 0, 125 },
	/* 6 organ        */ { 2, 4, 50, 8, 6, 100, 90, 60, 4, 100, 90, 0, 85 },
	/* 7 reed organ   */ { 2, 2, 70, 30, 30, 200, 85, 90, 20, 200, 80, 6, 80 },
	/* 8 soft guitar  */ { 2, 6, 40, 6, 1, 1000, 0, 140, 1, 260, 6, 0, 115 },
	/* 9 drive guitar */ { 2, 2, 120, 60, 3, 2500, 55, 90, 2, 1500, 70, 4, 75 },
	/* 10 muted guitar*/ { 2, 6, 60, 10, 1, 220, 0, 60, 1, 120, 0, 0, 110 },
	/* 11 finger bass */ { 2, 2, 76, 16, 2, 1100, 20, 80, 1, 320, 14, 0, 140 },
	/* 12 slap bass   */ { 2, 4, 100, 20, 1, 800, 10, 70, 1, 260, 14, 0, 130 },
	/* 13 synth bass  */ { 1, 2, 110, 40, 2, 700, 30, 60, 1, 300, 26, 0, 125 },
	/* 14 strings     */ { 2, 2, 54, 40, 90, 400, 85, 260, 60, 500, 70, 8, 78 },
	/* 15 slow strings*/ { 2, 2, 44, 30, 200, 600, 85, 420, 150, 600, 70, 8, 78 },
	/* 16 pizzicato   */ { 2, 4, 46, 8, 1, 260, 0, 120, 1, 120, 0, 0, 125 },
	/* 17 choir       */ { 2, 2, 28, 14, 110, 500, 85, 300, 90, 500, 70, 10, 90 },
	/* 18 brass       */ { 2, 2, 90, 34, 26, 300, 80, 90, 44, 240, 62, 5, 84 },
	/* 19 soft brass  */ { 2, 2, 60, 20, 50, 400, 82, 130, 70, 300, 60, 5, 86 },
	/* 20 sax         */ { 2, 4, 72, 24, 24, 300, 78, 90, 20, 300, 60, 9, 82 },
	/* 21 clarinet    */ { 2, 4, 56, 0, 22, 300, 85, 80, 18, 300, 80, 6, 90 },
	/* 22 flute       */ { 2, 2, 20, 6, 36, 300, 88, 100, 20, 200, 60, 10, 105 },
	/* 23 square lead */ { 2, 4, 86, 0, 3, 200, 90, 50, 2, 200, 100, 4, 72 },
	/* 24 saw lead    */ { 2, 2, 110, 60, 4, 200, 88, 60, 2, 200, 95, 4, 68 },
	/* 25 soft lead   */ { 2, 2, 50, 20, 14, 300, 85, 100, 10, 300, 70, 6, 84 },
	/* 26 pad         */ { 2, 5, 40, 14, 160, 700, 82, 480, 200, 900, 60, 8, 74 },
	/* 27 glassy pad  */ { 2, 7, 46, 6, 40, 1500, 40, 600, 10, 1600, 30, 6, 82 },
	/* 28 plucked     */ { 2, 6, 74, 26, 1, 900, 0, 120, 1, 400, 14, 0, 100 },
	/* 29 steel drum  */ { 2, 5, 60, 6, 1, 700, 0, 200, 1, 240, 6, 0, 110 },
	/* 30 wood        */ { 2, 9, 70, 20, 1, 130, 0, 60, 1, 60, 0, 0, 130 },
	/* 31 noise       */ { 2, 13, 220, 120, 30, 900, 40, 300, 10, 900, 70, 0, 60 },
	/* 32 a phone's   */ { 2, 6, 34, 0, 2, 100, 100, 12, 2, 100, 100, 0, 80 },
};
static const uint8_t programs[129] = {
	0, 0, 1, 1, 2, 2, 3, 3,         4, 4, 4, 5, 5, 5, 4, 28,        6, 6, 6, 6, 7, 7, 7, 7,         8, 8, 8, 8, 10, 9, 9, 9,
	11, 11, 11, 11, 12, 12, 13, 13, 14, 14, 14, 14, 14, 16, 8, 5,   14, 15, 14, 15, 17, 17, 17, 18, 18, 18, 18, 19, 19, 18, 18, 19,
	20, 20, 20, 20, 21, 20, 21, 21, 22, 22, 22, 22, 22, 22, 22, 22, 23, 24, 25, 25, 9, 17, 24, 13,  26, 26, 24, 17, 26, 27, 26, 26,
	27, 26, 27, 27, 26, 24, 26, 27, 28, 28, 28, 28, 29, 7, 14, 21,  4, 4, 29, 30, 5, 5, 13, 31,     31, 31, 31, 22, 4, 31, 31, 31,
	32,
};

// Drums: where the tone starts and ends (Hz) and how fast it gets there, how long it lasts (ms), and how much is noise
// and how thin that is
struct Drum { uint16_t from, to, sweep, length; uint8_t noise, thin, loud; };
static const struct Drum kinds[] = {
	{ 160, 48, 24, 190, 6, 0, 210 },     // 0 bass drum
	{ 240, 180, 30, 130, 70, 1, 130 },   // 1 snare
	{ 900, 700, 10, 60, 60, 1, 100 },    // 2 side stick
	{ 1000, 900, 10, 110, 96, 1, 110 },  // 3 clap
	{ 8000, 8000, 1, 45, 100, 2, 70 },   // 4 closed hat
	{ 8000, 8000, 1, 260, 100, 2, 64 },  // 5 open hat
	{ 5000, 5000, 1, 900, 98, 2, 80 },   // 6 crash
	{ 3300, 3300, 1, 420, 80, 2, 50 },   // 7 ride
	{ 0, 0, 60, 260, 10, 0, 170 },       // 8 tom, by its note
	{ 560, 540, 10, 160, 4, 0, 90 },     // 9 cowbell
	{ 0, 0, 20, 160, 8, 0, 130 },        // 10 hand drum, by its note
	{ 6000, 6000, 1, 70, 100, 2, 56 },   // 11 shaker
	{ 2400, 2300, 10, 50, 10, 0, 90 },   // 12 wood
	{ 5200, 5100, 10, 380, 20, 0, 50 },  // 13 triangle
};
static const uint8_t drums[47] = {   // from 35
	0, 0, 2, 1, 3, 1, 8, 4, 8, 4, 8, 5, 8, 8, 6, 8, 7, 6, 7, 11, 6, 9, 6, 11, 7, 10, 10, 10, 10, 10, 10, 10, 9, 9, 11, 11, 12, 12, 11, 11, 12, 12, 12, 10, 10,
	13, 13,
};

static int32_t sine[1024];       // a point, and in the upper half how far it is to the next
static uint16_t gains[513];     // of 65536, for each 0.1875 dB quieter

// Between a recording's samples: WIDE of them, weighed for each 256th of the way, so nothing is heard above what was recorded
enum { WIDE = 16, SHIFTS = 256 };
static int16_t between[SHIFTS][WIDE];

// --- The phone's own speaker, as a chain of second order filters (the weights times 2^28). What small speakers of phones
// are sold as gives 800 Hz as their resonance in a closed cubic centimetre, and patents about them 3.5 kHz for the space in
// front; how high the two peaks are is a judgement.
enum { SPEAKER = 3 };
static const int64_t speaker[SPEAKER][5] = {
	{ 255458574, -510917148, 255458574, -509254141, 244144699 },   // the cone on its springs: 12 dB an octave below 800 Hz
	{ 292156505, -417957277, 183756738, -417957277, 207477787 },   // the hollow in front of it: 5 dB up around 3500 Hz
	{ 70866421, 141732842, 70866421, -48274583, 63304811 },   // and little past 10000 Hz
};
static uint32_t steps[128], parts[257];   // a note's step through a sine wave (2^32), and the 256ths of a semitone (16.16)

void soundTables(void) {
	if (steps[0]) {
		return;
	}
	amrTables();
	for (int i = 0, next = 0; i < 1024; i++) {
		int const now = next;
		next = (int16_t) (mathSin((double) (i + 1) * (6.28318530717958647692 / 1024)) * 32767);
		sine[i] = (next - now) * 65536 + (now & 0xFFFF);
	}
	double const pi = 3.14159265358979323846;
	for (int i = 0; i < SHIFTS; i++) {
		double weights[WIDE], all = 0;
		for (int k = 0; k < WIDE; k++) {
			double const x = k - (WIDE / 2 - 1) - (double) i / SHIFTS, far = x / (WIDE / 2);
			double const window = far <= -1 || far >= 1 ? 0 : 0.42 + 0.5 * mathSin(pi * far + pi / 2) + 0.08 * mathSin(2 * pi * far + pi / 2);
			weights[k] = (x == 0 ? 0.94 : mathSin(0.94 * pi * x) / (pi * x)) * window;
			all += weights[k];
		}
		for (int k = 0; k < WIDE; k++) {
			double const w = weights[k] / all * 16384;
			between[i][k] = (int16_t) (w < 0 ? w - 0.5 : w + 0.5);
		}
	}
	// (By multiplying only, so every host has the same)
	double const semitone = 1.05946309435929526456, part = 1.00022565930507071;
	double step = 13.75 / SOUND_HZ * 4294967296.0;   // (note 9 is an A)
	for (int i = 9; i < 128; i++) {
		steps[i] = (uint32_t) step;
		step *= semitone;
	}
	for (int i = 0; i < 9; i++) {
		steps[i] = steps[i + 12] / 2;
	}
	double g = 65535;
	for (int i = 0; i < 513; i++) {
		gains[i] = (uint16_t) g;
		g *= 0.978644590807736;
	}
	double p = 65536;
	for (int i = 0; i < 257; i++) {
		parts[i] = (uint32_t) p;
		p *= part;
	}
}

static int32_t wave(uint32_t phase) {
	int32_t const at = sine[phase >> 22];
	return (int16_t) at + (((at >> 16) * (int32_t) (phase >> 12 & 1023)) >> 10);
}

// What's taken off a level each block, of 65536, to fall by most of it in ms
static int32_t fall(int ms) {
	int32_t const blocks = ms * SOUND_CLOCK / 1000;
	return blocks < 4 ? 40000 : 196608 / blocks > 40000 ? 40000 : 196608 / blocks;
}

static void step(int32_t* level, int32_t rising, int attack, int decay, int sustain, int release, int stage) {
	if (stage == RELEASED) {
		*level -= (int32_t) (((int64_t) *level * fall(release)) >> 16) + 64;
	} else if (rising) {
		int32_t const blocks = attack * SOUND_CLOCK / 1000;
		*level += FULL / (blocks > 0 ? blocks : 1);
	} else {
		int32_t const to = FULL / 100 * sustain;
		*level -= (int32_t) (((int64_t) (*level - to) * fall(decay)) >> 16);
	}
	*level = *level < 0 ? 0 : *level > FULL ? FULL : *level;
}

static uint32_t hertz(uint32_t hz) { return (uint32_t) (((uint64_t) hz << 32) / SOUND_HZ); }

// --- The voices tunes bring along: two or four waves that bend each other, as in Yamaha's chips. Times and depths are those
// Yamaha gives for its chips of this kind; the detuning of a few cents is left out.
enum { SILENT = 96 << 20 };

static int32_t loudness(int32_t quiet) {
	return quiet >= SILENT ? 0 : quiet <= 0 ? 65535 : gains[quiet / (3 << 16)];
}

// One of the 32 waves: sines, sines cut flat, triangles and saws; whole, halved, folded, and so on
static int32_t shaped(int kind, uint32_t phase) {
	int const cut = kind & 7;
	uint32_t const half = phase >> 31, quarter = phase >> 30 & 1;
	if (cut == 6) {
		return half ? -32767 : 32767;
	}
	if (cut == 7) {
		// (A saw that falls as a logarithm: half as loud each sixteenth of the way)
		return kind > 7 ? 0 : half ? -loudness((int32_t) (~phase >> 21) * (3 << 16) / 2) / 2 : loudness((int32_t) (phase >> 21) * (3 << 16) / 2) / 2;
	}
	if (cut == 4 || cut == 5) {
		if (half) {
			return 0;
		}
		phase <<= 1;
	}
	int32_t y;
	switch (kind >> 3) {
	case 0: y = wave(phase); break;
	case 1: y = wave(phase) * 2; y = y > 32767 ? 32767 : y < -32767 ? -32767 : y; break;
	case 2: y = (int32_t) ((phase + (1u << 30)) >> 15); y = y > 65535 ? 98303 - y : y - 32768; break;
	default: y = (int32_t) phase >> 16; break;
	}
	return cut == 1 ? (half ? 0 : y) : cut == 2 || cut == 5 ? (y < 0 ? -y : y) : cut == 3 ? (quarter ? 0 : y < 0 ? -y : y) : y;
}

// A block of a wave's rise and fall: how far below full it is
static void swell(const uint8_t* w, struct Voice* v, int i, int note) {
	int const scale = note < 15 ? 0 : (note - 15) / 6, more = w[0] & 1 ? scale : scale >> 2;
	int32_t* const quiet = &v->quiet[i];
	int const level = w[2] & 15;
	int32_t const to = level == 15 ? 93 << 20 : level * (3 << 20);
	int rate;
	if (v->stage == RELEASED && !(w[0] & 8)) {
		rate = w[1] >> 4;
	} else if (!v->falling[i]) {
		rate = w[2] >> 4;
		if (rate) {
			int const r = 4 * rate + more;
			int64_t const by = r >= 60 ? 65536 : 20 * (int64_t) ((4 + (r & 3)) << (r >> 2));
			*quiet = by >= 65536 ? 0 : (int32_t) (*quiet - (*quiet * by >> 16));
			if (*quiet < 3 << 16) {
				*quiet = 0;
				v->falling[i] = 1;
			}
		}
		return;
	} else {
		rate = *quiet < to ? w[1] & 15 : w[0] >> 4;
	}
	if (rate) {
		int const r = 4 * rate + more > 63 ? 63 : 4 * rate + more;
		int64_t const next = *quiet + 356 * (int64_t) ((4 + (r & 3)) << (r >> 2));
		bool const stops = v->stage != RELEASED && *quiet < to && next > to;
		*quiet = stops ? to : next > SILENT ? SILENT : (int32_t) next;
	}
}

// A block of the voice, or false when it's silent for good
static bool playOwn(struct Voice* v, const uint8_t* d, int32_t pitch, int32_t out[BLOCK], bool mute) {
	// Which waves are heard, and which bend the second, the third and the fourth, by the voice's arrangement
	static const uint8_t heard[8] = { 2, 3, 15, 8, 8, 10, 9, 13 };
	static const uint8_t bends[8][3] = { { 1, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 2, 5 }, { 1, 2, 4 }, { 1, 0, 4 }, { 0, 2, 4 }, { 0, 2, 0 } };
	static const uint16_t sways[4] = { 18, 40, 59, 70 };   // tenths of Hz
	static const uint8_t cents[4] = { 9, 17, 35, 69 };     // (256ths of a semitone)
	static const int32_t dips[4] = { 1363149, 2936013, 6081741, 12373197 };
	int const kind = d[1] & 7, waves = kind < 2 ? 2 : 4, note = pitch >> 8;
	uint32_t const sway = (uint32_t) ++v->beats * (4294967295u / (SOUND_CLOCK * 10) * sways[d[1] >> 6]);
	int32_t const swing = wave(sway), dip = (32767 + swing) >> 1;
	int32_t from[4] = { 0 }, slope[4] = { 0 };
	uint32_t by[4] = { 0 };
	bool alive = false;
	for (int i = 0; i < waves; i++) {
		const uint8_t* const w = d + 2 + 7 * i;
		static const int slopes[4] = { 0, 4, 2, 8 };   // (quieter by 3, 1.5 or 6 dB an octave)
		int32_t const high = (39 + note - 69) * slopes[w[3] & 3], fixed = (w[3] >> 2) * (3 << 18) + (high > 0 ? high << 16 : 0);
		int32_t const shake = w[4] & 16 ? (int32_t) ((int64_t) dips[w[4] >> 5 & 3] * dip >> 15) : 0;
		int32_t const was = loudness(v->quiet[i] + fixed + shake);
		swell(w, v, i, note);
		from[i] = was;
		slope[i] = (loudness(v->quiet[i] + fixed + shake) - was) / BLOCK;
		int32_t at = pitch + (w[4] & 1 ? swing * cents[w[4] >> 1 & 3] >> 15 : 0) + 12 * 256 * (1 - (d[0] & 3));
		at = at < 0 ? 0 : at > 127 * 256 ? 127 * 256 : at;
		uint64_t const base = ((uint64_t) steps[at >> 8] * parts[at & 255]) >> 16;
		by[i] = (uint32_t) (w[5] >> 4 ? base * (w[5] >> 4) : base / 2);
		alive |= (heard[kind] >> i & 1) && (v->quiet[i] < SILENT || (!v->falling[i] && w[2] >> 4 && v->stage != RELEASED));
	}
	for (int n = 0; n < BLOCK && !mute; n++) {
		int32_t y[4] = { 0 }, sum = 0;
		for (int i = 0; i < waves; i++) {
			const uint8_t* const w = d + 2 + 7 * i;
			int64_t bend = 0;
			for (int k = 0; i && k < i; k++) {
				bend += bends[kind][i - 1] >> k & 1 ? (int64_t) y[k] * (1 << 19) : 0;
			}
			if (w[6] & 7) {
				bend += (int64_t) (v->before[i][0] + v->before[i][1]) / 2 * (1 << 18) >> (7 - (w[6] & 7));
			}
			y[i] = (int32_t) ((int64_t) shaped(w[6] >> 3, v->turn[i] + (uint32_t) bend) * (from[i] + slope[i] * n) >> 16);
			v->before[i][1] = v->before[i][0];
			v->before[i][0] = y[i];
			v->turn[i] += by[i];
			sum += heard[kind] >> i & 1 ? y[i] : 0;
		}
		out[n] = sum;
	}
	return alive;
}

// A block of a drum the chip has a recording of. Which recording is which drum was worked out from where tunes play them; the
// sound is ours, at the file's speed, for as long as it says, fading as it says.
static bool playDrum(struct PhoneState* s, struct Voice* v, const uint8_t* d, int32_t out[BLOCK], bool mute) {
	static const struct { uint16_t from, to, sweep, usual; uint8_t noise, thin, loud; } made[8] = {
		{ 170, 52, 22, 12000, 5, 0, 230 },   // bass drum
		{ 260, 185, 25, 19000, 62, 0, 150 }, // snare
		{ 150, 92, 60, 8000, 8, 0, 190 },    // tom
		{ 0, 0, 1, 16000, 100, 1, 80 },      // (3 and 4 weren't met: hats)
		{ 0, 0, 1, 16000, 100, 1, 80 },
		{ 0, 0, 1, 16000, 100, 1, 64 },      // ride
		{ 0, 0, 1, 14000, 100, 1, 110 },     // crash
		{ 900, 700, 10, 16000, 50, 1, 110 }, // (others)
	};
	int const which = d[0] & 127, kind = which < 7 ? which : 7;
	uint32_t const says = (uint32_t) (d[1] << 8 | d[2]), speed = says < 1000 ? 1000 : says > SOUND_HZ ? SOUND_HZ : says;
	uint32_t const back = (uint32_t) (d[7] << 8 | d[8]), end = (uint32_t) (d[9] << 8 | d[10]);
	bool const again = back < end;
	uint32_t const ms = (again ? back : end) * 1000 / speed;
	if (!v->beats) {
		v->level[0] = v->level[1] = FULL;
		v->quiet[0] = 0;
		for (int i = 0; i < VOICES; i++) {   // (hit again, it starts again)
			struct Voice* const o = &s->voices[i];
			if (o != v && o->sound == v->sound && o->channel == v->channel && o->own == v->own && o->note == v->note && o->age - v->age < 0) {
				o->sound = 0;
			}
		}
	}
	v->beats++;
	int32_t const loud = v->level[0] >> 8, fixed = (d[6] >> 2) * (3 << 18);
	int32_t const was = (int32_t) ((int64_t) loudness(v->quiet[0] + fixed) * loud >> 16);
	step(&v->level[0], 0, 0, (int) ms + 1, again ? 40 : 0, 0, 0);
	step(&v->level[1], 0, 0, made[kind].sweep * 3, 0, 0, 0);
	int const rate = v->stage == RELEASED && !(d[3] & 8) ? d[4] >> 4 : d[3] >> 4;
	if (rate) {
		int32_t const next = v->quiet[0] + 356 * (4 << rate);
		v->quiet[0] = next > SILENT ? SILENT : next;
	}
	int32_t const now = (int32_t) ((int64_t) loudness(v->quiet[0] + fixed) * (v->level[0] >> 8) >> 16), slope = (now - was) / BLOCK;
	uint32_t const from = hertz(made[kind].from), to = hertz(made[kind].to), noises = hertz(speed);
	uint32_t const tone = (uint32_t) ((to + (((uint64_t) (from - to) * (uint32_t) (v->level[1] >> 8)) >> 16)) * speed / made[kind].usual);
	int const noise = made[kind].noise;
	for (int n = 0; n < BLOCK && !mute; n++) {
		uint32_t const at = v->phase[1];
		v->phase[0] += tone;
		v->phase[1] += noises;
		if (v->phase[1] < at || noises == 0) {   // the next sample of what would be the recording
			v->noise ^= v->noise << 13;
			v->noise ^= v->noise >> 17;
			v->noise ^= v->noise << 5;
			int32_t const x = (int16_t) v->noise;
			v->before[0][0] = v->before[0][1];
			v->before[0][1] = made[kind].thin ? (x - v->last[0]) / 2 : x;
			v->last[0] = x;
		}
		int32_t const hiss = v->before[0][0] + (int32_t) ((int64_t) (v->before[0][1] - v->before[0][0]) * (v->phase[1] >> 16) >> 16);
		int32_t const y = (wave(v->phase[0]) * (100 - noise) + hiss * noise) / 100;
		out[n] = (int32_t) ((int64_t) y * (was + slope * n) >> 16) * made[kind].loud / 100;
	}
	return v->quiet[0] < SILENT && (again || (uint32_t) v->beats * 1000 / SOUND_CLOCK < ms);
}

static struct Voice* freeVoice(struct PhoneState* s) {
	struct Voice* best = &s->voices[0];
	for (int i = 0; i < VOICES; i++) {
		struct Voice* const v = &s->voices[i];
		if (!v->sound) {
			return v;
		}
		bool const released = v->stage == RELEASED, bestReleased = best->stage == RELEASED;
		if (released != bestReleased ? released : v->age - best->age < 0) {
			best = v;
		}
	}
	return best;
}

static void press(struct PhoneState* s, int sound, int channel, int note, int velocity, int hz, int own) {
	struct Voice* const v = freeVoice(s);
	const struct Playing* const p = &s->sounds[sound];
	*v = (struct Voice) { .sound = sound + 1, .channel = channel, .note = note, .velocity = velocity, .hz = hz, .age = s->voiceAge++, .noise = 0x1234567,
		.patch = programs[p->channels[channel].program > TONE ? 0 : p->channels[channel].program], .rising = 3, .own = own };
	for (int i = 0; i < 4; i++) {
		v->quiet[i] = SILENT;
	}
	if (own) {
		v->patch = 0;
	} else if (channel == DRUMS && !hz) {
		v->patch = -1 - (note >= 35 && note < 35 + (int) sizeof(drums) ? drums[note - 35] : 12);
		v->level[0] = v->level[1] = FULL;
		v->rising = 0;
		if (v->patch == -1 - 4) {   // (a closed hat stops an open one)
			for (int i = 0; i < VOICES; i++) {
				if (s->voices[i].sound == sound + 1 && s->voices[i].patch == -1 - 5) {
					s->voices[i].sound = 0;
				}
			}
		}
	}
}

static void release(struct PhoneState* s, int sound, int channel, int note, bool all) {
	bool const held = s->sounds[sound].channels[channel].pedal;
	for (int i = 0; i < VOICES; i++) {
		struct Voice* const v = &s->voices[i];
		if (v->sound == sound + 1 && v->channel == channel && v->patch >= 0 && v->stage != RELEASED && (all || v->note == note)) {
			if (held && !all) {
				v->held = 1;
			} else {
				v->stage = RELEASED;
			}
			if (!all) {
				return;
			}
		}
	}
}

static void silence(struct PhoneState* s, int sound) {
	for (int i = 0; i < VOICES; i++) {
		if (s->voices[i].sound == sound + 1) {
			s->voices[i].sound = 0;
		}
	}
}

static void resetChannels(struct Playing* p) {
	for (int i = 0; i < 16; i++) {
		p->channels[i] = (struct Channel) { .volume = 100, .expression = 127, .pan = 64, .bend = 8192, .range = 2, .parameter = 0x3FFF };
	}
}

static void happen(struct PhoneState* s, int sound, const struct SoundEvent* e, bool heard) {
	struct Playing* const p = &s->sounds[sound];
	int const channel = e->status & 15, a = e->a & 127, b = e->b & 127;
	struct Channel* const c = &p->channels[channel];
	switch (e->status >> 4) {
	case 8: release(s, sound, channel, a, false); break;
	case 9:
		if (!b) {
			release(s, sound, channel, a, false);
		} else if (heard) {
			press(s, sound, channel, a, b, 0, e->voice);
		}
		break;
	case 11:
		switch (a) {
		case 6: if (!c->parameter) c->range = (uint8_t) (b < 24 ? b : 24); break;
		case 7: c->volume = (uint8_t) b; break;
		case 10: c->pan = (uint8_t) b; break;
		case 11: c->expression = (uint8_t) b; break;
		case 64:
			c->pedal = b >= 64;
			for (int i = 0; i < VOICES && !c->pedal; i++) {
				if (s->voices[i].sound == sound + 1 && s->voices[i].channel == channel && s->voices[i].held) {
					s->voices[i].held = 0;
					s->voices[i].stage = RELEASED;
				}
			}
			break;
		case 98: case 99: c->parameter = 0x3FFF; break;
		case 100: c->parameter = (uint16_t) ((c->parameter & 0x3F80) | b); break;
		case 101: c->parameter = (uint16_t) ((c->parameter & 127) | b << 7); break;
		case 120: case 123: release(s, sound, channel, 0, true); break;
		case 121: c->expression = 127; c->pedal = 0; c->bend = 8192; break;
		default: break;
		}
		break;
	case 12: c->program = (uint8_t) (e->b ? TONE : a); break;
	case 14: c->bend = (uint16_t) (a | b << 7); break;
	case 15:
		if (e->status == TONE_ON && heard) {
			press(s, sound, 0, 0, 127, e->a | e->b << 8, 0);
		} else if (e->status == TONE_OFF) {
			release(s, sound, 0, 0, true);
		}
		break;
	default: break;
	}
}

static const struct SoundEvent* eventsOf(const struct Vm* vm, const struct Playing* p, uint32_t* count) {
	const struct SoundEvent* const e = (const struct SoundEvent*) (const void*) arrayData(vm, p->data, count);
	*count /= sizeof(*e);
	return e;
}

// A tune from there on, with the channels as what came before leaves them
static void seek(const struct Vm* vm, struct PhoneState* s, int sound, uint32_t clock) {
	struct Playing* const p = &s->sounds[sound];
	uint32_t count = 0;
	const struct SoundEvent* const e = eventsOf(vm, p, &count);
	resetChannels(p);
	for (p->at = 0; p->at < count && e[p->at].time < clock && e[p->at].status != TUNE_END; p->at++) {
		happen(s, sound, &e[p->at], false);
	}
	p->clock = clock;
	p->fraction = 0;
}

// The end of it: from the start again, or no more; Java is told
static void ended(struct Vm* vm, struct PhoneState* s, int sound) {
	struct Playing* const p = &s->sounds[sound];
	bool const again = p->loops < 0 || --p->loops > 0;
	phonePost(vm, EVENT_SOUND, p->id, again);
	if (!again) {
		if (p->recorded) {
			p->id = 0;
		} else {
			p->ending = 1;   // (what still sounds dies away)
			for (int c = 0; c < 16; c++) {
				p->channels[c].pedal = 0;
				release(s, sound, c, 0, true);
			}
		}
	} else if (p->recorded) {
		p->at = p->fraction = p->clock = 0;
	} else {
		for (int c = 0; c < 16; c++) {
			release(s, sound, c, 0, true);
		}
		seek(vm, s, sound, 0);
	}
}

// The data of a voice the tune brought, or NULL
static const uint8_t* ownVoice(const struct Vm* vm, const struct Playing* p, int own) {
	uint32_t count = 0;
	const struct SoundEvent* const e = eventsOf(vm, p, &count);
	if (own < 1 || !count || e[count - 1].status != TUNE_VOICES || (uint32_t) own > e[count - 1].time || e[count - 1].time > (count - 1) / (FM_BYTES / sizeof(*e))) {
		return NULL;
	}
	return (const uint8_t*) &e[count - 1 - (e[count - 1].time - (uint32_t) own + 1) * (FM_BYTES / sizeof(*e))];
}

// (mute: only how it goes on, for a phone nobody hears)
static void playVoice(const struct Vm* vm, struct PhoneState* s, struct Voice* v, int32_t mix[BLOCK][2], bool mute) {
	const struct Playing* const p = &s->sounds[(v->sound - 1) & (SOUNDS - 1)];
	const struct Channel* const c = &p->channels[v->channel & 15];
	int32_t const loud = v->velocity * (c->volume & 127) / 127 * (c->expression & 127) / 127;
	int32_t gain = loud * loud / 127 * (p->volume & 127) / 100;
	int32_t const was = v->level[0], was2 = v->level[1];
	int32_t const left = c->pan & 64 ? 128 - (c->pan & 127) : 64, right = c->pan & 64 ? 64 : c->pan & 127;
	int32_t out[BLOCK];
	if (v->own) {
		const uint8_t* const d = ownVoice(vm, p, v->own);
		int32_t const at = (v->note & 127) * 256 + (((int32_t) (c->bend & 16383) - 8192) * (c->range & 31) >> 5);
		if (!d || !(d[0] & FM_DRUM ? playDrum(s, v, d, out, mute) : playOwn(v, d, at < 0 ? 0 : at > 127 * 256 ? 127 * 256 : at, out, mute))) {
			v->sound = 0;
			return;
		}
		for (int i = 0; i < BLOCK && !mute; i++) {
			int32_t const y = (int32_t) ((int64_t) out[i] * gain >> 7);
			mix[i][0] += y * left >> 7;
			mix[i][1] += y * right >> 7;
		}
		return;
	}
	if (v->patch < 0) {
		const struct Drum* const d = &kinds[(unsigned) (-1 - v->patch) % (sizeof(kinds) / sizeof(*kinds))];
		uint32_t const own = steps[v->note & 127] >> 1, from = d->from ? hertz(d->from) : own * 3 / 2, to = d->to ? hertz(d->to) : own;
		uint32_t const now = to + (uint32_t) (((uint64_t) (from - to) * (uint32_t) (v->level[1] >> 8)) >> 16);
		step(&v->level[0], 0, 0, d->length * 3 / 2, 0, 0, 0);
		step(&v->level[1], 0, 0, d->sweep * 3, 0, 0, 0);
		gain = gain * d->loud / 100;
		for (int i = 0; i < BLOCK && !mute; i++) {
			v->phase[0] += now;
			v->noise ^= v->noise << 13;
			v->noise ^= v->noise >> 17;
			v->noise ^= v->noise << 5;
			int32_t n = (int16_t) v->noise;
			for (int k = 0; k < d->thin; k++) {
				int32_t const x = n;
				n = (n - v->last[k]) / 2;
				v->last[k] = x;
			}
			out[i] = (wave(v->phase[0]) * (100 - d->noise) + n * d->noise * (1 + d->thin / 2)) / 100;
		}
		if (v->level[0] < FULL / 800) {
			v->sound = 0;
		}
	} else {
		const struct Patch* const k = &patches[(unsigned) v->patch % (sizeof(patches) / sizeof(*patches))];
		step(&v->level[0], v->rising & 1, k->attack, k->decay, k->sustain, k->release, v->stage);
		step(&v->level[1], v->rising & 2, k->attack2, k->decay2, k->sustain2, k->release, v->stage);
		v->rising &= ~((v->level[0] >= FULL ? 1 : 0) | (v->level[1] >= FULL ? 2 : 0));
		int32_t const sway = k->vibrato && ++v->beats > SOUND_CLOCK / 4 ? wave((uint32_t) v->beats * (4294967295u / SOUND_CLOCK * 11 / 2)) * k->vibrato >> 14 : 0;
		int32_t const pitch = (v->note & 127) * 256 + (((int32_t) (c->bend & 16383) - 8192) * (c->range & 31) >> 5) + sway;
		int32_t const at = pitch < 0 ? 0 : pitch > 127 * 256 ? 127 * 256 : pitch;
		uint32_t const base = v->hz ? hertz((uint32_t) v->hz & 0xFFFF) : (uint32_t) (((uint64_t) steps[at >> 8] * parts[at & 255]) >> 16);
		uint32_t const carrier = (uint32_t) ((uint64_t) base * k->carrier / 2), modulator = (uint32_t) ((uint64_t) base * k->modulator / 2);
		// (High notes are duller, as they'd fold back past half the sampling rate)
		int32_t const high = at > 84 * 256 ? 256 - (at - 84 * 256) / 46 : 256;
		int32_t const depth = k->depth * (high < 0 ? 0 : high) >> 8;
		gain = gain * k->loud / 100;
		uint32_t phase = v->phase[0], phase2 = v->phase[1];
		int32_t m = v->last[0], level = was2;
		int32_t const rise = (v->level[1] - was2) / BLOCK, feedback = k->feedback;
		for (int i = 0; i < BLOCK && !mute; i++) {
			m = (wave(phase2 + (uint32_t) (m * feedback) * 64) * (level >> 9)) >> 15;
			out[i] = wave(phase + (uint32_t) (m * depth) * 1024);
			phase += carrier;
			phase2 += modulator;
			level += rise;
		}
		v->phase[0] = phase;
		v->phase[1] = phase2;
		v->last[0] = m;
		if (v->level[0] < FULL / 800 && !(v->rising & 1)) {
			v->sound = 0;
		}
	}
	int32_t const slope = (v->level[0] - was) / BLOCK;
	if (v->patch >= 0) {
		// (Within 32767 times 65536)
		for (int i = 0; i < BLOCK && !mute; i++) {
			out[i] = ((out[i] * ((was + slope * i) >> 8)) >> 16) * gain >> 7;
		}
		for (int i = 0; i < BLOCK && !mute; i++) {
			mix[i][0] += out[i] * left >> 7;
			mix[i][1] += out[i] * right >> 7;
		}
		return;
	}
	for (int i = 0; i < BLOCK && !mute; i++) {
		int32_t const y = (int32_t) (((int64_t) out[i] * ((was + slope * i) >> 8)) >> 16) * gain >> 7;
		mix[i][0] += y * left >> 7;
		mix[i][1] += y * right >> 7;
	}
}

static void playRecording(struct Vm* vm, struct PhoneState* s, int sound, int32_t mix[BLOCK][2], bool mute) {
	struct Playing* const p = &s->sounds[sound];
	uint32_t count = 0;
	const int16_t* const from = (const int16_t*) (const void*) arrayData(vm, p->data, &count);
	uint32_t const by = (uint32_t) (((uint64_t) ((uint32_t) p->rate % 96001) << 16) / SOUND_HZ);
	count /= 2;
	for (int i = 0; i < BLOCK; i++) {
		if (p->at >= count) {
			ended(vm, s, sound);
			if (!p->id || !count) {
				p->id = 0;
				return;
			}
		}
		const int16_t* const weights = between[p->fraction >> 8 & (SHIFTS - 1)];
		int32_t sum = 0;   // (the weights' sizes add up to less than 2^15)
		if (mute) {
			// (nobody hears it)
		} else if (p->at >= WIDE / 2 - 1 && count > WIDE / 2 && p->at < count - WIDE / 2) {
			const int16_t* const around = from + p->at - (WIDE / 2 - 1);
			for (int k = 0; k < WIDE; k++) {
				sum += around[k] * weights[k];
			}
		} else {
			for (int k = 0; k < WIDE; k++) {
				int64_t const at = (int64_t) p->at + k - (WIDE / 2 - 1);
				sum += at >= 0 && at < count ? from[at] * weights[k] : 0;
			}
		}
		int32_t const y = (int32_t) (sum >> 14) * (p->volume & 127) / 100;
		mix[i][0] += y;
		mix[i][1] += y;
		uint32_t const next = p->fraction + by;
		p->at += next >> 16;
		p->fraction = next & 0xFFFF;
	}
}

// One speaker for both sides. What it remembers is in the state, so a state replays exactly.
static int32_t throughSpeaker(struct PhoneState* s, int32_t x) {
	int64_t in = (int64_t) x << 8;
	for (int i = 0; i < SPEAKER; i++) {
		int32_t* const was = s->speaker[i];   // in, in before, out, out before
		const int64_t* const w = speaker[i];
		int64_t const out = (in * w[0] + was[0] * w[1] + was[1] * w[2] - was[2] * w[3] - was[3] * w[4] + (1 << 27)) >> 28;
		was[1] = was[0];
		was[0] = (int32_t) in;
		was[3] = was[2];
		was[2] = (int32_t) (out < -(1 << 30) ? -(1 << 30) : out > 1 << 30 ? 1 << 30 : out);
		in = was[2];
	}
	return (int32_t) (in >> 8);
}

// The frame's sound, as far as the game got in it
void soundFrame(struct Phone* phone) {
	struct Vm* const vm = phone->vm;
	struct PhoneState* const s = phone->state;
	for (int block = 0; block < FRAME_SAMPLES / BLOCK; block++) {
		int32_t mix[BLOCK][2] = { { 0 } };
		bool quiet = true;
		for (int i = 0; i < SOUNDS; i++) {
			struct Playing* const p = &s->sounds[i];
			if (!p->id) {
				continue;
			}
			if (p->recorded) {
				playRecording(vm, s, i, mix, phone->mute);
				quiet = false;
				continue;
			}
			uint32_t count = 0;
			const struct SoundEvent* const e = eventsOf(vm, p, &count);
			for (int most = 0; !p->ending && p->id && most < 4096; most++) {
				if (p->at >= count || (e[p->at].time <= p->clock && e[p->at].status == TUNE_END)) {
					if (!p->clock) {
						p->loops = 1;   // (nothing in it: once is enough)
					}
					ended(vm, s, i);
					break;
				}
				if (e[p->at].time > p->clock) {
					break;
				}
				happen(s, i, &e[p->at++], true);
			}
			p->clock++;
			if (p->ending) {
				bool sounding = false;
				for (int v = 0; v < VOICES && !sounding; v++) {
					sounding = s->voices[v].sound == i + 1;
				}
				p->id = sounding ? p->id : 0;
			}
		}
		for (int i = 0; i < VOICES; i++) {
			if (s->voices[i].sound) {
				playVoice(vm, s, &s->voices[i], mix, phone->mute);
				quiet = false;
			}
		}
		if (phone->mute || (quiet && !phone->speaker)) {
			memset(phone->audio[block * BLOCK], 0, sizeof(phone->audio[0]) * BLOCK);
			continue;
		}
		for (int i = 0; i < BLOCK && phone->speaker; i++) {
			mix[i][0] = mix[i][1] = throughSpeaker(s, (mix[i][0] + mix[i][1]) / 2);
		}
		for (int i = 0; i < BLOCK; i++) {
			for (int side = 0; side < 2; side++) {
				// Straight up to three quarters, and bent into the rest
				int32_t v = mix[i][side] >> 1;
				int32_t const size = v < 0 ? -v : v;
				if (size > 24576) {
					int64_t const over = size - 24576;
					int32_t const to = 24576 + (int32_t) (8191 * over / (over + 8191));
					v = v < 0 ? -to : to;
				}
				phone->audio[block * BLOCK + i][side] = (int16_t) v;
			}
		}
	}
}

// --- arq/Sound

static struct Playing* playing(struct PhoneState* s, int id) {
	struct Playing* const p = &s->sounds[id & (SOUNDS - 1)];
	return id > 0 && p->id == id && !p->ending ? p : NULL;
}

static int32_t msOf(const struct Playing* p) {
	return p->recorded ? (int32_t) ((uint64_t) p->at * 1000 / (p->rate > 0 ? (unsigned) p->rate : 1)) : (int32_t) ((uint64_t) p->clock * 1000 / SOUND_CLOCK);
}

// (data, recorded, rate, from ms, loops, volume): its number, 0 when too many play. loops is -1 for ever.
NATIVE(soundStart) {
	struct PhoneState* const s = phoneOf(vm)->state;
	NOT_NULL(args[0]);
	int n = -1;
	for (int i = 0; i < SOUNDS; i++) {
		if (!s->sounds[i].id) {
			n = i;
			break;
		}
		n = n < 0 && s->sounds[i].ending ? i : n;
	}
	if (n < 0) {
		args[0] = 0;
		return NATIVE_OK;
	}
	silence(s, n);
	s->soundCount = (s->soundCount + 1) & 0xFFFFFF;
	struct Playing* const p = &s->sounds[n];
	*p = (struct Playing) { .id = (int32_t) (s->soundCount * SOUNDS + (unsigned) n + (s->soundCount ? 0 : SOUNDS)), .data = REF(0), .recorded = args[1] != 0,
		.rate = args[2], .loops = args[4], .volume = args[5] };
	int64_t const from = args[3] > 0 ? args[3] : 0;
	if (p->recorded) {
		p->at = (uint32_t) (from * p->rate / 1000);
	} else {
		seek(vm, s, n, (uint32_t) (from * SOUND_CLOCK / 1000));
	}
	args[0] = p->id;
	return NATIVE_OK;
}

NATIVE(soundStop) {   // where it was, in ms, -1 when it had ended
	struct PhoneState* const s = phoneOf(vm)->state;
	struct Playing* const p = playing(s, args[0]);
	args[0] = -1;
	if (p) {
		args[0] = msOf(p);
		silence(s, (int) (p - s->sounds));
		p->id = 0;
	}
	return NATIVE_OK;
}

NATIVE(soundAt) {
	const struct Playing* const p = playing(phoneOf(vm)->state, args[0]);
	args[0] = p ? msOf(p) : -1;
	return NATIVE_OK;
}

NATIVE(soundVolume) {
	struct Playing* const p = playing(phoneOf(vm)->state, args[0]);
	if (p) {
		p->volume = args[1] < 0 ? 0 : args[1] > 100 ? 100 : args[1];
	}
	return NATIVE_OK;
}

// (data, kind, about): what plays it, with whether it's a recording, its rate and its ms in about; null when it
// isn't one this knows
NATIVE(soundRead) {
	NOT_NULL(args[0]);
	NOT_NULL(args[2]);
	uint32_t length = 0, room = 0;
	const uint8_t* const data = arrayData(vm, REF(0), &length);
	int32_t* const about = (int32_t*) (void*) arrayData(vm, REF(2), &room);
	struct Tune tune;
	bool const read = room >= 3 && phoneTune(data, length, (enum TuneKind) args[1], &tune);
	args[0] = 0;
	if (!read) {
		return NATIVE_OK;
	}
	about[0] = tune.recorded;
	about[1] = tune.rate;
	about[2] = tune.ms;
	vm->s->left -= (int32_t) (tune.size / 4);
	Ref const made = newArray(vm, TYPE(T_BYTE, 1), tune.size < INT32_MAX ? (int32_t) tune.size : INT32_MAX);
	if (made) {
		memcpy(arrayData(vm, made, &length), tune.data, tune.size);
	}
	free(tune.data);
	args[0] = (int32_t) made;
	return made ? NATIVE_OK : NATIVE_THROW;
}

const struct NativeName soundNatives[] = {
	{ "arq/Sound.start([BZIIII)I", soundStart },
	{ "arq/Sound.stop(I)I", soundStop },
	{ "arq/Sound.at(I)I", soundAt },
	{ "arq/Sound.volume(II)V", soundVolume },
	{ "arq/Sound.read([BI[I)[B", soundRead },
	{ NULL, NULL },
};
