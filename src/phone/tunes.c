/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Sound files into what sound.c plays: MIDI files (RP-001), MIDP's tone sequences, Nokia's ringing tones,
// iMelody's, Yamaha's SMAF and WAVE files, and AMR and MP3 ones by way of amr.c and mp3.c. Nothing in them is trusted.

#include "phone/amr.h"
#include "phone/phone.h"

#include <stdlib.h>
#include <string.h>

enum { MOST_EVENTS = 1 << 18, TRACKS = 64 };

struct Writer { struct SoundEvent* events; size_t count, room; bool failed; };

static void put(struct Writer* w, uint64_t time, int status, int a, int b) {
	if (w->count == w->room) {
		size_t const room = w->room ? w->room * 2 : 512;
		struct SoundEvent* const more = room <= MOST_EVENTS ? realloc(w->events, room * sizeof(*more)) : NULL;
		if (!more) {
			w->failed = true;
			return;
		}
		w->events = more;
		w->room = room;
	}
	w->events[w->count++] = (struct SoundEvent) { time < 0xFFFFFFFF ? (uint32_t) time : 0xFFFFFFFF, (uint8_t) status, (uint8_t) a, (uint8_t) b, 0 };
}

static void putNote(struct Writer* w, uint64_t time, int channel, int key, int loud, int voice) {
	size_t const before = w->count;
	put(w, time, 0x90 | channel, key, loud);
	if (w->count > before) {
		w->events[before].voice = (uint8_t) voice;
	}
}

static bool finish(struct Writer* w, uint64_t end, struct Tune* tune) {
	if (w->count == w->room) {
		w->count -= w->count > 0;   // (room for the end)
	}
	put(w, end, TUNE_END, 0, 0);
	if (!w->events || (w->failed && w->count < 2)) {
		free(w->events);
		return false;
	}
	*tune = (struct Tune) { .data = (uint8_t*) w->events, .size = w->count * sizeof(*w->events), .rate = SOUND_CLOCK,
		.ms = (int32_t) (end * 1000 / SOUND_CLOCK) };
	return true;
}

static uint32_t big(const uint8_t* p, int bytes) {
	uint32_t v = 0;
	for (int i = 0; i < bytes; i++) {
		v = v << 8 | p[i];
	}
	return v;
}

// --- MIDI

struct Track { const uint8_t* at; const uint8_t* end; uint64_t tick; int status; };

static uint32_t variable(struct Track* t) {
	uint32_t v = 0;
	for (int i = 0; i < 4 && t->at < t->end; i++) {
		uint8_t const b = *t->at++;
		v = v << 7 | (b & 127);
		if (!(b & 128)) {
			break;
		}
	}
	return v;
}

static bool readMidi(const uint8_t* data, size_t size, struct Tune* tune) {
	struct Track tracks[TRACKS];
	int count = 0;
	size_t at = 8 + (size_t) big(data + 4, 4);
	int const division = (int) big(data + 12, 2);
	while (at <= size && size - at >= 8 && count < TRACKS) {
		size_t const says = big(data + at + 4, 4), has = says < size - at - 8 ? says : size - at - 8;
		if (!memcmp(data + at, "MTrk", 4)) {
			struct Track t = { data + at + 8, data + at + 8 + has, 0, 0 };
			t.tick = variable(&t);
			tracks[count++] = t;
		}
		at += 8 + has;
	}
	// Time in millionths of a second times ticks a beat, so nothing's rounded as it goes
	bool const frames = division & 0x8000;
	uint64_t const per = frames ? (uint64_t) (256 - (division >> 8)) * (uint64_t) ((division & 255) ? division & 255 : 1) : (uint64_t) (division ? division : 96);
	uint64_t tempo = frames ? 1000000 : 500000, now = 0, tick = 0;
	struct Writer w = { 0 };
	#define CLOCK(time) ((time) / per * SOUND_CLOCK / 1000000 + (time) / per * SOUND_CLOCK % 1000000 / 500000)
	for (;;) {
		struct Track* t = NULL;
		for (int i = 0; i < count; i++) {
			if (tracks[i].at < tracks[i].end && (!t || tracks[i].tick < t->tick)) {
				t = &tracks[i];
			}
		}
		if (!t || w.failed) {
			break;
		}
		uint64_t const gone = t->tick - tick;
		now += (gone < 1 << 28 ? gone : 1 << 28) * tempo;
		tick = t->tick;
		if (CLOCK(now) > (uint64_t) SOUND_CLOCK * 3600 * 4) {
			break;
		}
		int status = *t->at;
		if (status & 128) {
			t->at++;
		} else {
			status = t->status;
		}
		if (status == 0xFF) {
			int const kind = t->at < t->end ? *t->at++ : 0x2F;
			uint32_t length = variable(t);
			length = length < (size_t) (t->end - t->at) ? length : (uint32_t) (t->end - t->at);
			if (kind == 0x51 && length >= 3 && !frames) {
				tempo = big(t->at, 3);
			}
			t->at = kind == 0x2F ? t->end : t->at + length;
		} else if (status == 0xF0 || status == 0xF7) {
			uint32_t const length = variable(t);
			t->at += length < (size_t) (t->end - t->at) ? length : (size_t) (t->end - t->at);
		} else if (status >= 0x80 && status < 0xF0) {
			int const needs = status >> 4 == 12 || status >> 4 == 13 ? 1 : 2;
			t->status = status;
			if (t->end - t->at < needs) {
				t->at = t->end;
				continue;
			}
			if (status >> 4 != 10 && status >> 4 != 13) {
				put(&w, CLOCK(now), status, t->at[0] & 127, needs == 2 ? t->at[1] & 127 : 0);
			}
			t->at += needs;
		} else {
			t->at = t->end;   // (not a MIDI file's any more)
			continue;
		}
		if (t->at < t->end) {
			t->tick += variable(t);
		}
	}
	return finish(&w, CLOCK(now), tune);
	#undef CLOCK
}

// --- MIDP's tone sequences (javax.microedition.media.control.ToneControl)

enum { SILENCE = -1, VERSION = -2, TEMPO = -3, RESOLUTION = -4, BLOCK_START = -5, BLOCK_END = -6, PLAY_BLOCK = -7, SET_VOLUME = -8, REPEAT = -9 };

struct Tones { const int8_t* data; size_t size; size_t blocks[128]; uint64_t clock; uint64_t tempo, resolution; int volume; struct Writer w; };

static bool playTones(struct Tones* t, size_t at, int inside, int depth) {
	int times = 1;
	for (; at + 1 < t->size; at += 2) {
		int const what = t->data[at], value = t->data[at + 1];
		if (t->w.failed || t->clock > (uint64_t) 1 << 40) {
			return false;
		}
		if (what >= SILENCE) {
			if (value < 1) {
				return false;
			}
			for (; times > 0; times--) {
				// A whole note is four beats of tempo * 4 a minute; time's in 2^-20 of the clock
				uint64_t const long_ = ((uint64_t) value * 60 * SOUND_CLOCK << 20) / (t->resolution * t->tempo);
				if (what >= 0) {
					put(&t->w, t->clock >> 20, 0x90, what, t->volume * 127 / 100);
					put(&t->w, (t->clock + long_) >> 20, 0x80, what, 0);
				}
				t->clock += long_;
			}
			times = 1;
		} else if (what == REPEAT) {
			if (value < 2) {
				return false;
			}
			times = value;
		} else if (what == SET_VOLUME) {
			if (value < 0 || value > 100) {
				return false;
			}
			t->volume = value;
		} else if (what == PLAY_BLOCK) {
			if (value < 0 || !t->blocks[value] || depth > 8 || !playTones(t, t->blocks[value], value, depth + 1)) {
				return false;
			}
		} else if (what == BLOCK_END) {
			return value == inside;
		} else if (what == BLOCK_START) {
			if (inside >= 0 || value < 0) {
				return false;
			}
			t->blocks[value] = at + 2;
			do {
				at += 2;
			} while (at + 1 < t->size && !(t->data[at] == BLOCK_END && t->data[at + 1] == value));
			if (at + 1 >= t->size) {
				return false;
			}
		} else {
			return false;
		}
	}
	return inside < 0;
}

static bool readTones(const uint8_t* data, size_t size, struct Tune* tune) {
	struct Tones t = { .data = (const int8_t*) data, .size = size & ~(size_t) 1, .tempo = 30, .resolution = 64, .volume = 100 };
	size_t at = 2;
	if (size < 4 || (size & 1) || t.data[0] != VERSION || t.data[1] != 1) {
		return false;
	}
	if (t.data[at] == TEMPO) {
		if (t.data[at + 1] < 5) {
			return false;
		}
		t.tempo = (uint64_t) t.data[at + 1];
		at += 2;
	}
	if (at + 1 < t.size && t.data[at] == RESOLUTION) {
		if (t.data[at + 1] < 1) {
			return false;
		}
		t.resolution = (uint64_t) t.data[at + 1];
		at += 2;
	}
	put(&t.w, 0, 0xC0, 0, 1);
	if (!playTones(&t, at, -1, 0)) {
		free(t.w.events);
		return false;
	}
	return finish(&t.w, t.clock >> 20, tune);
}

// --- Nokia's ringing tones (Smart Messaging, the ringing tone programming language): fields of bits, one after the other

struct Bits { const uint8_t* data; size_t size, at; };   // at and size in bits

static unsigned bits(struct Bits* b, int count) {
	unsigned v = 0;
	for (int i = 0; i < count; i++, b->at++) {
		v = v << 1 | (b->at < b->size ? b->data[b->at >> 3] >> (7 - (b->at & 7)) & 1 : 0);
	}
	return v;
}

struct Ringing { struct Writer w; uint64_t clock; unsigned tempo, octave, style, volume; };

static void ringingPattern(struct Ringing* r, struct Bits* b, unsigned length) {
	static const uint16_t tempos[32] = { 25, 28, 31, 35, 40, 45, 50, 56, 63, 70, 80, 90, 100, 112, 125, 140, 160, 180, 200, 225, 250, 285, 320, 355, 400, 450, 500, 565,
		635, 715, 800, 900 };
	static const uint8_t lengths[4][2] = { { 1, 1 }, { 3, 2 }, { 7, 4 }, { 2, 3 } };   // plain, dotted, double dotted, two thirds
	while (length-- && b->at < b->size && !r->w.failed) {
		switch (bits(b, 3)) {
		case 1: {
			unsigned const note = bits(b, 4), part = bits(b, 3), more = bits(b, 2);
			uint64_t const whole = ((uint64_t) 240 * SOUND_CLOCK << 20) / r->tempo;
			uint64_t const lasts = (whole >> (part < 6 ? part : 5)) * lengths[more][0] / lengths[more][1];
			if (note && note < 13) {
				// Natural notes have a rest before the next, staccato ones a long one
				uint64_t const sounds = r->style == 1 ? lasts : r->style == 2 ? lasts / 2 : lasts - lasts / 16;
				int const key = (int) (57 + 12 * r->octave + 2 + note);   // (the first scale's A is 440 Hz)
				put(&r->w, r->clock >> 20, 0x90, key, (int) (r->volume * 8 + 7));
				put(&r->w, (r->clock + sounds) >> 20, 0x80, key, 0);
			}
			r->clock += lasts;
			break;
		}
		case 2: r->octave = bits(b, 2); break;
		case 3: r->style = bits(b, 2); break;
		case 4: r->tempo = tempos[bits(b, 5)]; break;
		case 5: r->volume = bits(b, 4); break;
		default: return;
		}
	}
}

static bool readRinging(const uint8_t* data, size_t size, struct Tune* tune) {
	struct Bits b = { data, size * 8, 0 };
	struct Ringing r = { .tempo = 63, .octave = 1, .volume = 7 };
	put(&r.w, 0, 0xC0, 0, 1);
	bool sound = false;
	for (unsigned commands = bits(&b, 8); commands && b.at < b.size; commands--) {
		unsigned const command = bits(&b, 7);
		if (command == 0x25 || command == 0x22) {   // ringing tone programming; Unicode
			b.at = (b.at + 7) & ~(size_t) 7;
			continue;
		}
		if (command != 0x1D) {
			break;
		}
		sound = true;
		unsigned const kind = bits(&b, 3);
		if (kind == 1) {
			b.at += bits(&b, 4) * 8;   // its name
		} else if (kind != 2) {
			break;
		}
		size_t patterns[4] = { 0 };
		unsigned sizes[4] = { 0 };
		for (unsigned count = bits(&b, 8); count && b.at < b.size && !r.w.failed; count--) {
			if (bits(&b, 3)) {
				break;
			}
			unsigned const id = bits(&b, 2), loops = bits(&b, 4), length = bits(&b, 8);
			if (length) {
				patterns[id] = b.at;
				sizes[id] = length;
			} else if (!patterns[id]) {
				break;
			}
			size_t after = b.at;
			for (unsigned i = 0; i <= (loops < 15 ? loops : 0); i++) {
				struct Bits again = { data, size * 8, patterns[id] };
				ringingPattern(&r, &again, sizes[id]);
				after = length ? again.at : after;
			}
			b.at = after;
		}
		break;
	}
	if (!sound || r.w.count < 2) {
		free(r.w.events);
		return false;
	}
	return finish(&r.w, r.clock >> 20, tune);
}

// --- iMelody (.imy, version 1.2): a tune written out in letters, a line for each thing it says about it

struct Melody {
	struct Writer w;
	const char* at;
	const char* end;
	uint64_t clock;             // 2^20ths of the sound clock
	int beat, style, volume, read;
};

static int melodyNumber(struct Melody* m, int most) {
	int n = 0;
	while (m->at < m->end && *m->at >= '0' && *m->at <= '9') {
		n = n < 10000 ? n * 10 + *m->at - '0' : n;
		m->at++;
	}
	return n > most ? most : n;
}

static void melodyVolume(struct Melody* m) {   // after its V
	if (m->at < m->end && (*m->at == '+' || *m->at == '-')) {
		m->volume += *m->at++ == '+' ? 1 : -1;
		m->volume = m->volume < 0 ? 0 : m->volume > 15 ? 15 : m->volume;
	} else {
		m->volume = melodyNumber(m, 15);
	}
}

// How long the note or rest that ends here is
static uint64_t melodyLength(struct Melody* m) {
	int const part = m->at < m->end && *m->at >= '0' && *m->at <= '5' ? *m->at++ - '0' : 2;
	uint64_t const lasts = (((uint64_t) 240 * SOUND_CLOCK << 20) / (uint64_t) m->beat) >> part;
	char const more = m->at < m->end ? *m->at : 0;
	m->at += more == '.' || more == ':' || more == ';';
	return more == '.' ? lasts * 3 / 2 : more == ':' ? lasts * 7 / 4 : more == ';' ? lasts * 2 / 3 : lasts;
}

// To the end, or the bracket that ends a part to repeat
static void melodyPart(struct Melody* m, bool inside) {
	const char* const from = m->at;
	int again = -1, octave = 4, sharp = 0;
	while (m->at < m->end && !m->w.failed && ++m->read < 100000) {
		char const c = *m->at++;
		if (c == '*') {
			octave = melodyNumber(m, 8);
		} else if (c == '#' || c == '&') {
			sharp = c == '#' ? 1 : -1;
		} else if (c >= 'a' && c <= 'g' && !(m->end - m->at >= 5 && !memcmp(m->at - 1, "backo", 5))) {
			static const int8_t keys[7] = { 9, 11, 0, 2, 4, 5, 7 };
			int const key = 33 + 12 * octave + keys[c - 'a'] - 9 + 12 + sharp;   // (the lowest octave's A is 55 Hz)
			uint64_t const lasts = melodyLength(m), sounds = m->style == 1 ? lasts : m->style == 2 ? lasts / 2 : lasts - lasts / 20;
			if (m->volume && key < 128) {
				put(&m->w, m->clock >> 20, 0x90, key, m->volume * 8 + 7);
				put(&m->w, (m->clock + sounds) >> 20, 0x80, key, 0);
			}
			m->clock += lasts;
			octave = 4;   // (it's said for each note)
			sharp = 0;
		} else if (c == 'r') {
			m->clock += melodyLength(m);
		} else if (c == 'V') {
			melodyVolume(m);
		} else if (c == '(' && !inside) {
			melodyPart(m, true);
		} else if (c == '@' && inside) {
			int const times = melodyNumber(m, 255);
			again = again < 0 ? times ? times - 1 : 0 : again;   // (0 is for ever: it's played once, as whoever plays it repeats it)
		} else if (c == ')' && inside) {
			if (again <= 0) {
				return;
			}
			again--;
			m->at = from;
		} else if (c == 'l' || c == 'v' || c == 'b') {   // ledon, vibeoff, backon: lights and such
			while (m->at < m->end && *m->at != 'n' && *m->at != 'f') {
				m->at++;
			}
			m->at += m->at < m->end;
			m->at += m->at < m->end && *m->at == 'f';
		}
	}
}

// Whether a line starts with this, in capitals or not: some write "Melody:"
static bool headed(const char* line, size_t length, const char* name) {
	size_t i = 0;
	while (name[i] && i < length && (line[i] == name[i] || (name[i] >= 'A' && name[i] <= 'Z' && line[i] == name[i] + 32))) {
		i++;
	}
	return !name[i];
}

static bool readMelody(const uint8_t* data, size_t size, struct Tune* tune) {
	struct Melody m = { .beat = 120, .volume = 7 };
	// (A long line goes on in the next, which starts with a space, or a tab: the melody is put in one first)
	char* const text = malloc(size + 1);
	size_t length = 0;
	bool within = false;
	put(&m.w, 0, 0xC0, 0, 1);
	for (size_t at = 0; text && at < size;) {
		size_t to = at;
		while (to < size && data[to] != '\r' && data[to] != '\n') {
			to++;
		}
		const char* const line = (const char*) data + at;
		size_t const long_ = to - at;
		struct Melody said = { .at = line + 5, .end = line + long_ };
		if (long_ && (*line == ' ' || *line == '\t') && within) {
			memcpy(text + length, line + 1, long_ - 1);
			length += long_ - 1;
		} else if (headed(line, long_, "MELODY:")) {
			memcpy(text + length, line + 7, long_ - 7);
			length += long_ - 7;
			within = true;
		} else if (long_) {
			within = false;
			if (long_ > 5 && headed(line, long_, "BEAT:")) {
				m.beat = melodyNumber(&said, 900);
				m.beat = m.beat < 25 ? 25 : m.beat;
			} else if (long_ > 7 && headed(line, long_, "STYLE:S")) {
				m.style = line[7] - '0';
			} else if (long_ > 8 && headed(line, long_, "VOLUME:V")) {
				said.at = line + 8;
				said.volume = 7;
				melodyVolume(&said);
				m.volume = said.volume;
			}
		}
		at = to + 1;
	}
	m.at = text;
	m.end = text ? text + length : NULL;
	if (length) {
		melodyPart(&m, false);
	}
	free(text);
	if (!length) {
		free(m.w.events);
		return false;
	}
	// (Some only have the phone shake, for as long as their rests: that's a tune too. With no rest it's half a second)
	m.clock = m.clock ? m.clock : (uint64_t) (SOUND_CLOCK / 2) << 20;
	return finish(&m.w, m.clock >> 20, tune);
}

// --- WAVE

static unsigned little(const uint8_t* p, int bytes) {
	unsigned v = 0;
	for (int i = bytes - 1; i >= 0; i--) {
		v = v << 8 | p[i];
	}
	return v;
}

static int16_t companded(uint8_t v, bool muLaw) {
	if (muLaw) {
		v = (uint8_t) ~v;
		int const s = (((v & 15) << 3) + 132) << (v >> 4 & 7);
		return (int16_t) (v & 128 ? 132 - s : s - 132);
	}
	v ^= 0x55;
	int const part = v >> 4 & 7, s = part ? (((v & 15) << 4) + 264) << (part - 1) : ((v & 15) << 4) + 8;
	return (int16_t) (v & 128 ? s : -s);
}

static const int16_t steps[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272,
	2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385,
	24623, 27086, 29794, 32767 };

static int adpcm(int code, int* value, int* index) {   // IMA's
	static const int8_t moves[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
	int const size = steps[*index];
	int const by = (size >> 3) + (code & 1 ? size >> 2 : 0) + (code & 2 ? size >> 1 : 0) + (code & 4 ? size : 0);
	*value += code & 8 ? -by : by;
	*value = *value < -32768 ? -32768 : *value > 32767 ? 32767 : *value;
	*index += moves[code & 7];
	*index = *index < 0 ? 0 : *index > 88 ? 88 : *index;
	return *value;
}

static bool readWave(const uint8_t* data, size_t size, struct Tune* tune) {
	const uint8_t* format = NULL;
	const uint8_t* sound = NULL;
	size_t length = 0;
	for (size_t at = 12; at <= size && size - at >= 8;) {
		size_t const says = little(data + at + 4, 4), has = says < size - at - 8 ? says : size - at - 8;
		if (!memcmp(data + at, "fmt ", 4) && has >= 16) {
			format = data + at + 8;
		} else if (!memcmp(data + at, "data", 4)) {
			sound = data + at + 8;
			length = has;
			break;
		}
		at += 8 + has + (has & 1);
	}
	if (!format || !sound) {
		return false;
	}
	unsigned const kind = little(format, 2), channels = little(format + 2, 2), rate = little(format + 4, 4), block = little(format + 12, 2),
		width = little(format + 14, 2);
	if (!channels || channels > 2 || rate < 1000 || rate > 96000 || length > 1 << 25) {
		return false;
	}
	if (kind == 0x55) {
		return phoneMp3(sound, length, tune);
	}
	int16_t* const out = malloc(length * (kind == 49 ? 10 : 6) + 16);   // six: 8 samples in 3 bytes at the most, but for GSM
	size_t count = 0;
	if (!out) {
		return false;
	}
	if (kind == 49 && channels == 1 && block == GSM_BYTES) {
		count = phoneGsm(sound, length, out);
	} else if (kind == 17 && width == 4 && block > 4 * channels) {
		for (size_t at = 0; at < length; at += block) {
			size_t const has = length - at < block ? length - at : block, first = count;
			for (unsigned c = 0; c < channels && has > 4 * channels; c++) {
				const uint8_t* const p = sound + at + 4 * c;
				int value = (int16_t) little(p, 2), index = p[2] > 88 ? 88 : p[2];
				size_t n = first;
				out[n] = (int16_t) (c ? (out[n] + value) / 2 : value);
				n++;
				// (Stereo has eight samples of one side and then eight of the other)
				for (size_t i = 4 * channels + 4 * c; i < has; i += 4 * channels) {
					for (size_t k = i; k < i + 4 && k < has; k++) {
						int const low = adpcm(sound[at + k] & 15, &value, &index), high = adpcm(sound[at + k] >> 4, &value, &index);
						out[n] = (int16_t) (c ? (out[n] + low) / 2 : low);
						out[n + 1] = (int16_t) (c ? (out[n + 1] + high) / 2 : high);
						n += 2;
					}
				}
				count = c && n < count ? count : n;
			}
		}
	} else if (kind == 17 && width == 3 && channels == 1 && block > 4) {
		// Three bits a sample, from the lowest up: which way, and how many halves of the step and a quarter
		for (size_t at = 0; at < length; at += block) {
			size_t const has = length - at < block ? length - at : block;
			if (has <= 4) {
				break;
			}
			int value = (int16_t) little(sound + at, 2), index = sound[at + 2] > 88 ? 88 : sound[at + 2];
			out[count++] = (int16_t) value;
			for (size_t bit = 32; bit + 3 <= has * 8; bit += 3) {
				unsigned const pair = sound[at + bit / 8] | (bit / 8 + 1 < has ? sound[at + bit / 8 + 1] << 8 : 0);
				int const code = (int) (pair >> (bit & 7) & 7), far = steps[index] * (2 * (code & 3) + 1) / 4;
				value += code & 4 ? -far : far;
				value = value < -32768 ? -32768 : value > 32767 ? 32767 : value;
				index += (code & 3) < 2 ? -1 : (code & 3) - 1;
				index = index < 0 ? 0 : index > 88 ? 88 : index;
				out[count++] = (int16_t) value;
			}
		}
	} else if ((kind == 1 && (width == 8 || width == 16)) || ((kind == 6 || kind == 7) && width == 8)) {
		size_t const each = width / 8 * channels;
		for (size_t at = 0; at + each <= length; at += each) {
			int sum = 0;
			for (unsigned c = 0; c < channels; c++) {
				const uint8_t* const p = sound + at + c * width / 8;
				sum += kind != 1 ? companded(*p, kind == 7) : width == 8 ? (*p - 128) * 256 : (int16_t) little(p, 2);
			}
			out[count++] = (int16_t) (sum / (int) channels);
		}
	} else {
		free(out);
		return false;
	}
	*tune = (struct Tune) { .data = (uint8_t*) out, .size = count * 2, .recorded = true, .rate = (int32_t) rate, .ms = (int32_t) ((uint64_t) count * 1000 / rate) };
	return true;
}

// Sun's .au: whole samples with the high byte first, or companded ones
static bool readAu(const uint8_t* data, size_t size, struct Tune* tune) {
	size_t const start = (size_t) data[4] << 24 | (size_t) data[5] << 16 | (size_t) data[6] << 8 | data[7];
	unsigned const kind = data[15], rate = (unsigned) data[17] << 16 | (unsigned) data[18] << 8 | data[19], channels = data[23], each = channels * (kind == 3 ? 2 : 1);
	if (start < 24 || start >= size || data[12] | data[13] | data[14] | data[16] | data[20] | data[21] | data[22] || (kind != 1 && kind != 2 && kind != 3 && kind != 27) ||
			!channels || channels > 2 || rate < 1000 || rate > 96000 || size > 1 << 25) {
		return false;
	}
	int16_t* const out = malloc((size - start) * sizeof(*out) + 16);
	size_t count = 0;
	for (size_t at = start; out && size - at >= each; at += each) {
		int sum = 0;
		for (unsigned c = 0; c < channels; c++) {
			const uint8_t* const p = data + at + c * (each / channels);
			sum += kind == 3 ? (int16_t) (p[0] << 8 | p[1]) : kind == 2 ? (int8_t) p[0] * 256 : companded(p[0], kind == 1);
		}
		out[count++] = (int16_t) (sum / (int) channels);
	}
	if (!count) {
		free(out);
		return false;
	}
	*tune = (struct Tune) { .data = (uint8_t*) out, .size = count * 2, .recorded = true, .rate = (int32_t) rate, .ms = (int32_t) ((uint64_t) count * 1000 / rate) };
	return true;
}

// --- Yamaha's SMAF (.mmf): its tunes of two kinds, and its recordings. Worked out from files: how the bytes are laid out by
// reading them, the lowest octave (36) from where it puts timpani and trombones. The voices a file brings along are messages
// for the chip, before the notes; those that play a recording out of the chip's own memory aren't there to be played, and
// the instrument of that number is.

struct Part { int channel, volume, expression, shift, program, bank; bool rhythm; };

// (A phrase's tune numbers its instruments from 0; those that are the phone's own have their number there in `named`)
struct Voices { int count, names; uint8_t named[16]; struct { int bank, program, key; uint8_t data[FM_BYTES]; } of[MOST_FM]; };

// The number of the voice for a bank and program (and key, of drums), from 1; 0 when the file has none
static int smafVoice(const struct Voices* v, int bank, int program, int key) {
	for (int i = v->count - 1; i >= 0; i--) {
		if (v->of[i].bank == bank && v->of[i].program == program && v->of[i].key == key) {
			return i + 1;
		}
	}
	return 0;
}

// A message for the chip: a voice, of the first chip's kind (five bytes a wave) or the later ones' (seven, sent with their
// top bits in a byte before)
static void smafMessage(struct Voices* v, const uint8_t* m, size_t length) {
	if (v->count >= MOST_FM) {
		return;
	}
	uint8_t* const out = v->of[v->count].data;
	int bank, program, key = 0;
	memset(out, 0, FM_BYTES);
	if (length >= 18 && m[0] == 0x43 && m[1] == 3) {
		bank = m[3];
		program = m[4];
		out[0] = m[6] & 3;
		out[1] = (uint8_t) ((m[5] & 0xC0) | (m[5] & 7));
		int const waves = (out[1] & 7) > 1 && length >= 28 ? 4 : 2;
		out[1] = (uint8_t) (waves == 2 ? out[1] & 0xC1 : out[1]);
		for (int i = 0; i < waves; i++) {
			const uint8_t* const from = m + 7 + 5 * i;
			uint8_t* const to = out + 2 + 7 * i;
			to[0] = (uint8_t) ((from[0] & 4 ? 0 : from[1] & 0xF0) | (from[0] & 3));   // (it stays, or goes on falling)
			memcpy(to + 1, from + 1, 3);
			to[4] = (uint8_t) ((from[4] & 0x30) << 1 | (from[4] & 8) << 1 | (from[4] & 0xC0) >> 5 | (from[0] >> 3 & 1));
			to[5] = from[0] & 0xF0;
			to[6] = (uint8_t) ((from[4] & 7) << 3 | (i ? 0 : m[5] >> 3 & 7));
		}
	} else if (length >= 11 && m[0] == 0x43 && m[1] == 0x79 && m[2] == 6 && m[3] == 0x7F && m[4] == 1 && !m[9]) {
		bank = m[5] << 8 | m[6];
		program = m[7];
		key = m[5] == 0x7D ? m[8] : 0;
		uint8_t raw[FM_BYTES] = { 0 };
		size_t made = 0;
		for (size_t i = 10; i < length && made < 31; i++) {
			if ((i - 10) & 7) {
				raw[made++] = (uint8_t) ((m[i] & 127) | (m[i - ((i - 10) & 7)] << ((i - 10) & 7) & 128));
			}
		}
		if (made < 17) {
			return;
		}
		memcpy(out, raw + 1, 30);   // (the first is a drum's key again)
		if (made < 31 && (out[1] & 7) > 1) {
			return;
		}
	} else if (length >= 11 && m[0] == 0x43 && m[1] == 0x79 && m[2] == 6 && m[3] == 0x7F && m[4] == 1 && m[5] == 0x7D && m[9] == 1) {
		// A drum that plays one of the chip's own recordings, which aren't there to be played: how it sounds is made up, but
		// how fast, how long, how loud and how it fades are the file's
		bank = m[5] << 8 | m[6];
		program = m[7];
		key = m[8];
		uint8_t raw[16] = { 0 };
		size_t made = 0;
		for (size_t i = 10; i < length && made < 16; i++) {
			if ((i - 10) & 7) {
				raw[made++] = (uint8_t) ((m[i] & 127) | (m[i - ((i - 10) & 7)] << ((i - 10) & 7) & 128));
			}
		}
		if (made < 16 || !(raw[15] & 128)) {
			return;
		}
		out[0] = (uint8_t) (FM_DRUM | (raw[15] & 127));
		memcpy(out + 1, raw, 2);        // its samples a second
		memcpy(out + 3, raw + 4, 4);    // how it fades and how loud it is, as a wave's
		memcpy(out + 7, raw + 11, 4);   // the samples where it goes back to, and from
	} else {
		return;
	}
	v->of[v->count].bank = bank;
	v->of[v->count].program = program;
	v->of[v->count++].key = key;
}

// The messages a track has before its notes
static void smafSetUp(struct Voices* v, const uint8_t* at, const uint8_t* end) {
	while (end - at > 2) {
		at += *at == 0xFF;   // (as the first kind of tune has them)
		if (*at++ != 0xF0) {
			break;
		}
		size_t length = 0;
		for (int i = 0; i < 4 && at < end; i++) {
			length = length << 7 | (*at & 127);
			if (*at++ < 128) {
				break;
			}
		}
		if (length > (size_t) (end - at)) {
			break;
		}
		smafMessage(v, at, length);
		at += length;
	}
}


static uint32_t smafTime(struct Track* t) {   // one byte or two
	uint32_t const v = t->at < t->end ? *t->at++ : 0;
	return v < 128 || t->at >= t->end ? v : ((v & 127) + 1) << 7 | *t->at++;
}

static const uint8_t* smafChunk(const uint8_t* at, const uint8_t* end, const char* name, size_t* length) {
	size_t const named = strlen(name);
	while (end - at >= 8) {
		size_t const says = big(at + 4, 4), has = says < (size_t) (end - at - 8) ? says : (size_t) (end - at - 8);
		if (!memcmp(at, name, named)) {
			*length = has;
			return at + 8;
		}
		at += 8 + has;
	}
	return NULL;
}

static int smafTicks(uint8_t base) {   // ms
	static const uint8_t times[2][4] = { { 1, 2, 4, 5 }, { 10, 20, 40, 50 } };
	return base & 0xEC ? 0 : times[base >> 4][base & 3];
}

static bool sortEvents(struct SoundEvent* events, size_t count) {   // by time, and otherwise as they were
	struct SoundEvent* const other = malloc((count + 1) * sizeof(*other));
	if (!other) {
		return false;
	}
	for (size_t run = 1; run < count; run *= 2) {
		for (size_t from = 0; from < count; from += run * 2) {
			size_t const middle = from + run < count ? from + run : count, end = from + run * 2 < count ? from + run * 2 : count;
			for (size_t a = from, b = middle, i = from; i < end; i++) {
				other[i] = b >= end || (a < middle && events[a].time <= events[b].time) ? events[a++] : events[b++];
			}
		}
		memcpy(events, other, count * sizeof(*other));
	}
	free(other);
	return true;
}

static void smafTrack(struct Writer* w, const uint8_t* head, struct Track t, const struct Voices* voices, int* channels, uint64_t* end) {
	struct Part parts[4];
	uint64_t const step = (uint64_t) smafTicks(head[2]), gate = (uint64_t) smafTicks(head[3]);
	for (int i = 0; i < 4; i++) {
		bool const rhythm = (head[4 + i / 2] >> (i & 1 ? 0 : 4) & 3) == 3;
		int channel = 9;
		if (!rhythm) {
			channel = *channels + (*channels >= 9);
			++*channels;
		}
		parts[i] = (struct Part) { .channel = channel, .volume = 127, .expression = 127, .rhythm = rhythm };
	}
	while (t.at < t.end && !w->failed) {
		if (t.end - t.at >= 4 && !big(t.at, 4)) {
			break;
		}
		t.tick += smafTime(&t) * step;
		uint64_t const now = t.tick * SOUND_CLOCK / 1000;
		if (t.at >= t.end) {
			break;
		}
		int const what = *t.at++, more = t.at < t.end ? *t.at : 0;
		if (what == 0xFF) {
			t.at += t.at < t.end;
			if (more == 0xF0 && t.at < t.end) {   // (the sound chip's own)
				size_t const length = *t.at++;
				t.at += length < (size_t) (t.end - t.at) ? length : (size_t) (t.end - t.at);
			}
		} else if (what) {
			struct Part* const p = &parts[what >> 6];
			uint64_t const until = (t.tick + smafTime(&t) * gate) * SOUND_CLOCK / 1000;
			int const own = smafVoice(voices, p->bank, p->program, 0);
			int const key = p->rhythm && !own ? p->program : 36 + (what >> 4 & 3) * 12 + (what & 15) + p->shift * 12;
			int const loud = p->rhythm ? 100 * p->volume * p->expression / (127 * 127) : 100;
			if (p->channel < 16 && key >= 0 && key < 128 && loud) {
				putNote(w, now, p->channel, key, loud, own);
				put(w, until, 0x80 | p->channel, key, 0);
			}
			*end = until > *end ? until : *end;
		} else {
			struct Part* const p = &parts[more >> 6];
			t.at += t.at < t.end;
			int kind = more & 15, value;
			if ((more & 0x30) == 0x30) {
				value = t.at < t.end ? *t.at++ : 0;
			} else if (!(more & 0x30) && kind) {   // expression, short: 2 to 14 for 31 to 127
				value = kind < 2 ? 0 : kind > 14 ? 127 : kind * 8 + 15;
				kind = 11;
			} else {
				continue;
			}
			if (kind == 2) {
				p->shift = (value & 127) > 4 ? 0 : value & 128 ? -(value & 127) : value;
				continue;
			}
			p->bank = kind == 1 ? value : p->bank;
			value &= 127;
			if (kind == 0) {
				p->program = value;
			} else if (kind == 7) {
				p->volume = value;
			} else if (kind == 11) {
				p->expression = value;
			}
			if (!p->rhythm && p->channel < 16) {
				if (kind == 0) {
					put(w, now, 0xC0 | p->channel, value < voices->names ? voices->named[value] : value, 0);
				} else if (kind == 7 || kind == 10 || kind == 11) {
					put(w, now, 0xB0 | p->channel, kind, value);
				}
			}
		}
	}
	uint64_t const last = t.tick * SOUND_CLOCK / 1000;
	*end = last > *end ? last : *end;
}

// The second kind, much like MIDI: every note says how long it lasts, and drums are the parts with bank 125.
static uint32_t smafLong(struct Track* t) {
	uint32_t v = 0;
	for (int i = 0; i < 4 && t->at < t->end; i++) {
		uint8_t const c = *t->at++;
		v = v << 7 | (c & 127);
		if (c < 128) {
			break;
		}
	}
	return v;
}

static void smafMobileTrack(struct Writer* w, const uint8_t* head, struct Track t, const struct Voices* voices, uint64_t* end) {
	uint64_t const step = (uint64_t) smafTicks(head[2]), gate = (uint64_t) smafTicks(head[3]);
	int loudness[16], bank[16] = { 0 }, program[16] = { 0 };
	bool rhythm[16];
	for (int i = 0; i < 16; i++) {
		loudness[i] = 64;
		rhythm[i] = i == 9;
	}
	while (t.at < t.end && !w->failed) {
		t.tick += smafLong(&t) * step;
		uint64_t const now = t.tick * SOUND_CLOCK / 1000;
		if (t.at >= t.end) {
			break;
		}
		int const what = *t.at++, kind = what >> 4, part = what & 15;
		if (what == 0xF0) {
			size_t const length = smafLong(&t);
			t.at += length < (size_t) (t.end - t.at) ? length : (size_t) (t.end - t.at);
			continue;
		}
		if (what == 0xFF) {
			if (t.at < t.end && *t.at++) {   // (the end)
				break;
			}
			continue;
		}
		int const needs = kind == 8 || kind == 12 || kind == 13 ? 1 : 2;
		if (kind < 8 || kind == 15 || t.end - t.at < needs) {
			break;
		}
		int const a = t.at[0] & 127, b = needs > 1 ? t.at[1] & 127 : 0, channel = rhythm[part] ? 9 : part;
		t.at += needs;
		if (kind == 8 || kind == 9) {
			loudness[part] = kind == 9 ? b : loudness[part];
			uint64_t const until = (t.tick + smafLong(&t) * gate) * SOUND_CLOCK / 1000;
			if (loudness[part]) {
				putNote(w, now, channel, a, loudness[part], smafVoice(voices, bank[part], program[part], bank[part] >> 8 == 0x7D ? a : 0));
				put(w, until, 0x80 | channel, a, 0);
			}
			*end = until > *end ? until : *end;
		} else if (kind == 11 && a == 32) {
			bank[part] = (bank[part] & 0x7F00) | b;
		} else if (kind == 11 && !a) {
			bank[part] = (bank[part] & 127) | b << 8;
			rhythm[part] = b == 125 || (part == 9 && b != 124);
		} else if (kind == 11) {
			put(w, now, 0xB0 | channel, a, b);
		} else if (kind == 12) {
			program[part] = a;
			if (!rhythm[part]) {
				put(w, now, 0xC0 | channel, a, 0);
			}
		} else if (kind == 14) {
			put(w, now, 0xE0 | channel, a, b);
		}
	}
	uint64_t const last = t.tick * SOUND_CLOCK / 1000;
	*end = last > *end ? last : *end;
}

// A phrase: a short tune by itself, of the first kind, with its instruments listed before it. Its first two bytes were 1 and 20
// in every one seen, the second taken to be the time's unit in ms
static void smafPhrase(struct Writer* w, const uint8_t* at, size_t length, struct Voices* voices, uint64_t* end) {
	static const uint8_t head[6] = { 0, 0, 0x11, 0x11, 0, 0 };
	size_t notes = 0, listed = 0;
	if (length < 2 || at[0] != 1 || at[1] != 20) {
		return;
	}
	const uint8_t* const last = at + length;
	const uint8_t* const sequence = smafChunk(at + 2, last, "SEQU", &notes), * voice = smafChunk(at + 2, last, "VOIC", &listed);
	for (const uint8_t* const over = voice + (voice ? listed : 0); voice && over - voice >= 8 && voices->names < 16; voices->names++) {
		size_t const says = big(voice + 4, 4), has = says < (size_t) (over - voice - 8) ? says : (size_t) (over - voice - 8);
		const uint8_t* const m = voice + 8;
		voices->named[voices->names] = (uint8_t) voices->names;
		if (!memcmp(voice, "DEVO", 4) && has) {
			voices->named[voices->names] = m[0] & 127;
		} else if (!memcmp(voice, "EXVO", 4) && has > 3 && m[0] == 0xFF && m[1] == 0xF0 && m[2] <= has - 3 && voices->count < MOST_FM) {
			int const before = voices->count;
			if (m[2] >= 33 && m[3] == 0x43 && m[4] == 4 && m[5] == 1) {   // (as the later chips' voices, but with whole bytes)
				memcpy(voices->of[voices->count++].data, m + 6, 30);
			} else {
				smafMessage(voices, m + 3, m[2]);
			}
			if (voices->count > before) {
				voices->of[before].bank = voices->of[before].key = 0;
				voices->of[before].program = voices->names;
			}
		}
		voice += 8 + has;
	}
	if (sequence) {
		int channels = 0;
		smafTrack(w, head, (struct Track) { sequence, sequence + notes, 0, 0 }, voices, &channels, end);
	}
}

static bool smafRecording(const uint8_t* at, const uint8_t* end, struct Tune* tune) {
	static const uint16_t rates[5] = { 4000, 8000, 11025, 22050, 44100 };
	static const uint8_t scales[8] = { 57, 57, 57, 57, 77, 102, 128, 153 };
	size_t length = 0;
	int const kind = at[2];
	const uint8_t* const sound = smafChunk(at + 6, end, "Awa", &length);
	if (!sound || !length || length > 1 << 24 || kind >> 4 != 1 || (kind & 15) > 4 || at[3] >> 4) {   // (one side, four bits)
		return false;
	}
	int16_t* const out = malloc(length * 4);
	if (!out) {
		return false;
	}
	int value = 0, step = 127;
	for (size_t i = 0; i < length * 2; i++) {
		int const code = sound[i / 2] >> (i & 1 ? 4 : 0) & 15, by = ((code & 7) * 2 + 1) * step / 8;
		value += code & 8 ? -by : by;
		value = value < -32768 ? -32768 : value > 32767 ? 32767 : value;
		step = step * scales[code & 7] / 64;
		step = step < 127 ? 127 : step > 24576 ? 24576 : step;
		out[i] = (int16_t) value;
	}
	int const rate = rates[kind & 15];
	*tune = (struct Tune) { .data = (uint8_t*) out, .size = length * 4, .recorded = true, .rate = rate, .ms = (int32_t) ((uint64_t) length * 2000 / (uint64_t) rate) };
	return true;
}

// Puts the voices after the tune's end
static bool withVoices(struct Tune* tune, const struct Voices* v) {
	size_t const all = tune->size + (size_t) v->count * FM_BYTES + sizeof(struct SoundEvent);
	uint8_t* const more = realloc(tune->data, all);
	if (!more) {
		free(tune->data);
		return false;
	}
	for (int i = 0; i < v->count; i++) {
		memcpy(more + tune->size + (size_t) i * FM_BYTES, v->of[i].data, FM_BYTES);
	}
	struct SoundEvent const last = { .time = (uint32_t) v->count, .status = TUNE_VOICES };
	memcpy(more + all - sizeof(last), &last, sizeof(last));
	tune->data = more;
	tune->size = all;
	return true;
}

static bool readSmaf(const uint8_t* data, size_t size, struct Tune* tune) {
	const uint8_t* const all = data + size;
	struct Voices* const voices = calloc(1, sizeof(*voices));
	if (!voices) {
		return false;
	}
	struct Writer w = { 0 };
	uint64_t end = 0;
	int channels = 0;
	size_t length = 0;
	for (const uint8_t* at = data + 8; (at = smafChunk(at, all, "MTR", &length)); at += length) {
		size_t const head = length && at[0] == 2 ? 20 : 6;
		size_t messages = 0;
		const uint8_t* const setup = length < head ? NULL : smafChunk(at + head, at + length, "Mtsu", &messages);
		if (setup) {
			smafSetUp(voices, setup, setup + messages);
		}
	}
	for (const uint8_t* at = data + 8; (at = smafChunk(at, all, "MTR", &length)); at += length) {
		size_t notes = 0;
		size_t const head = length && at[0] == 2 ? 20 : 6;   // (its packed kind, 1, isn't read)
		if (length < head || at[0] & ~2 || !smafTicks(at[2]) || !smafTicks(at[3])) {
			continue;
		}
		const uint8_t* const sequence = smafChunk(at + head, at + length, "Mtsq", &notes);
		if (sequence) {
			struct Track const track = { sequence, sequence + notes, 0, 0 };
			if (at[0]) {
				smafMobileTrack(&w, at, track, voices, &end);
			} else {
				smafTrack(&w, at, track, voices, &channels, &end);
			}
		}
	}
	if (!w.count) {
		const uint8_t* const phrase = smafChunk(data + 8, all, "MMMG", &length);
		if (phrase) {
			voices->count = 0;
			smafPhrase(&w, phrase, length, voices, &end);
		}
	}
	if (w.count) {
		bool made = false;
		if (sortEvents(w.events, w.count)) {
			made = finish(&w, end, tune) && (!voices->count || withVoices(tune, voices));
		} else {
			free(w.events);
		}
		free(voices);
		return made;
	}
	free(voices);
	free(w.events);
	const uint8_t* const recording = smafChunk(data + 8, all, "ATR", &length);
	return recording && length >= 6 && smafRecording(recording, recording + length, tune);
}

// A 3GP file, as phones recorded speech in: boxes in boxes, each with its size and name first. What's in the first one of
// that name between the two, NULL without one
static const uint8_t* boxIn(const uint8_t* at, const uint8_t* end, const char* name, const uint8_t** last) {
	while (at && end - at >= 8) {
		size_t const says = big(at, 4), all = says >= 8 && says < (size_t) (end - at) ? says : (size_t) (end - at);
		if (!memcmp(at + 4, name, 4)) {
			*last = at + all;
			return at + 8;
		}
		at += all;
	}
	return NULL;
}

static bool readSpeech(const uint8_t* data, size_t size, struct Tune* tune) {
	size_t count = 0;
	int16_t* const speech = phoneAmr(data, size, &count);
	if (!speech || !count) {
		free(speech);
		return false;
	}
	*tune = (struct Tune) { .data = (uint8_t*) speech, .size = count * 2, .recorded = true, .rate = AMR_HZ, .ms = (int32_t) (count / (AMR_HZ / 1000)) };
	return true;
}

// One part of what says how a track's to be read: which kind it is, and where it ends
static const uint8_t* partOf(const uint8_t* at, const uint8_t* end, int* kind, const uint8_t** last) {
	size_t length = 0;
	if (end - at < 2) {
		return NULL;
	}
	*kind = *at++;
	for (int i = 0; i < 4 && at < end; i++) {
		length = length << 7 | (*at & 127);
		if (!(*at++ & 128)) {
			break;
		}
	}
	*last = length < (size_t) (end - at) ? at + length : end;
	return at;
}

// Where an AAC track says how it's been made
static const uint8_t* aacConfig(const uint8_t* sample, const uint8_t* end, size_t* size) {
	// (After what every sound track has. A file that comes from a Mac can have more, or it one box further in)
	int const version = end - sample >= 18 ? sample[16] << 8 | sample[17] : 0;
	const uint8_t* at = sample + 36 + (version == 1 ? 16 : version == 2 ? 36 : 0);
	const uint8_t* last = end;
	const uint8_t* in = at < end ? boxIn(at, end, "esds", &last) : NULL;
	if (!in && at < end) {
		const uint8_t* waveEnd = end;
		const uint8_t* const wave = boxIn(at, end, "wave", &waveEnd);
		in = wave ? boxIn(wave, waveEnd, "esds", &last) : NULL;
	}
	int kind = 0;
	if (!in || last - in < 4 || !(in = partOf(in + 4, last, &kind, &last)) || kind != 3 || last - in < 3) {
		return NULL;
	}
	int const more = in[2];
	in += 3 + (more & 128 ? 2 : 0) + (more & 32 ? 2 : 0);
	if (more & 64 || in >= last || !(in = partOf(in, last, &kind, &last)) || kind != 4 || last - in < 13 || (in[0] != 0x40 && (in[0] < 0x66 || in[0] > 0x68))) {
		return NULL;
	}
	if (!(in = partOf(in + 13, last, &kind, &last)) || kind != 5) {
		return NULL;
	}
	*size = (size_t) (last - in);
	return in;
}

// Its AMR speech, put together as in a file of that kind, or its AAC
static bool read3gp(const uint8_t* data, size_t size, struct Tune* tune) {
	const uint8_t* moovEnd = NULL;
	const uint8_t* track = boxIn(data, data + size, "moov", &moovEnd);
	for (const uint8_t* end = NULL; (track = boxIn(track, moovEnd, "trak", &end)); track = end) {
		const uint8_t* e = end;
		const uint8_t* table = boxIn(track, e, "mdia", &e);
		table = boxIn(table, e, "minf", &e);
		table = boxIn(table, e, "stbl", &e);
		const uint8_t* kindEnd = NULL, * sizesEnd = NULL, * runsEnd = NULL, * chunksEnd = NULL;
		const uint8_t* const kind = boxIn(table, e, "stsd", &kindEnd);
		const uint8_t* const sizes = boxIn(table, e, "stsz", &sizesEnd);     // of the samples: one for all, or 0 and each one's
		const uint8_t* const runs = boxIn(table, e, "stsc", &runsEnd);       // from which chunk on, how many samples a chunk has
		const uint8_t* const chunks = boxIn(table, e, "stco", &chunksEnd);   // where they are in the file
		if (!kind || kindEnd - kind < 16 || !sizes || sizesEnd - sizes < 12 || !runs || runsEnd - runs < 20 || !chunks || chunksEnd - chunks < 8) {
			continue;
		}
		bool const speech = !memcmp(kind + 12, "samr", 4);
		size_t configSize = 0;
		const uint8_t* const config = !speech && !memcmp(kind + 12, "mp4a", 4) ? aacConfig(kind + 8, kindEnd, &configSize) : NULL;
		if (!speech && !config) {
			continue;
		}
		uint32_t const each = big(sizes + 4, 4), samples = big(sizes + 8, 4);
		size_t const listed = (size_t) (sizesEnd - sizes - 12) / 4, places = (size_t) (chunksEnd - chunks - 8) / 4, kinds = (size_t) (runsEnd - runs - 8) / 12;
		size_t const room = speech ? size + 6 : 2 * size;
		uint8_t* const all = malloc(room);
		size_t made = speech ? 6 : 0, run = 0;
		uint32_t sample = 0;
		for (size_t c = 0; all && c < places && c < big(chunks + 4, 4); c++) {
			while (run + 1 < kinds && big(runs + 8 + 12 * (run + 1), 4) <= c + 1) {
				run++;
			}
			size_t at = big(chunks + 8 + 4 * c, 4);
			for (uint32_t n = big(runs + 8 + 12 * run + 4, 4); n && sample < samples && (each || sample < listed); n--, sample++) {
				size_t const length = each ? each : big(sizes + 12 + 4 * (size_t) sample, 4);
				if (!length || at > size || length > size - at || length + 4 > room - made) {
					break;
				}
				if (!speech) {
					for (int i = 0; i < 4; i++) {
						all[made++] = (uint8_t) (length >> (24 - 8 * i));
					}
				}
				memcpy(all + made, data + at, length);
				made += length;
				at += length;
			}
		}
		bool good = false;
		if (all && speech && made > 6) {
			memcpy(all, "#!AMR\n", 6);
			good = readSpeech(all, made, tune);
		} else if (all && !speech) {
			good = phoneAacFrames(config, configSize, all, made, tune);
		}
		free(all);
		return good;
	}
	return false;
}

bool phoneTune(const uint8_t* data, size_t size, enum TuneKind kind, struct Tune* tune) {
	if (kind == TUNE_TONES) {
		return readTones(data, size, tune);
	}
	if (size >= 14 && !memcmp(data, "MThd", 4)) {
		return readMidi(data, size, tune);
	}
	if (size >= 12 && !memcmp(data, "RIFF", 4) && !memcmp(data + 8, "WAVE", 4)) {
		return readWave(data, size, tune);
	}
	if (size >= 14 && !memcmp(data, "BEGIN:IMELODY", 13)) {
		return readMelody(data, size, tune);
	}
	if (size >= 24 && !memcmp(data, ".snd", 4)) {
		return readAu(data, size, tune);
	}
	if (size >= 16 && !memcmp(data, "MMMD", 4)) {
		return readSmaf(data, size, tune);
	}
	if (size >= 7 && !memcmp(data, "#!AMR\n", 6)) {
		return readSpeech(data, size, tune);
	}
	if (size >= 8 && !memcmp(data, "#!AMR\r\n", 7)) {   // its line ends were changed on the way, as if it was text
		uint8_t* const all = malloc(size);
		size_t made = 0;
		for (size_t i = 0; all && i < size; i++) {
			if (data[i] != '\r' || i + 1 == size || data[i + 1] != '\n') {
				all[made++] = data[i];
			}
		}
		bool const good = all && made > 6 && readSpeech(all, made, tune);
		free(all);
		return good;
	}
	if (size >= 16 && !memcmp(data + 4, "ftyp", 4)) {
		return read3gp(data, size, tune);
	}
	static const uint8_t none[16];
	if (size >= 16 && !memcmp(data, none, 16)) {   // an MP3 whose first frame was wiped
		return phoneMp3(data, size, tune);
	}
	size_t const start = pastTags(data, size);
	if (size - start >= 8 && ((data[start] == 0xFF && (data[start + 1] & 0xF6) == 0xF0) || !memcmp(data + start, "ADIF", 4))) {
		return phoneAac(data + start, size - start, tune);
	}
	if (size >= 4 && (data[0] == 0xFF || !memcmp(data, "ID3", 3))) {
		return phoneMp3(data, size, tune);
	}
	if (size >= 4 && data[0] == 0xFE && data[1] == 1) {
		return readTones(data, size, tune);
	}
	return size >= 4 && data[0] < 8 && readRinging(data, size, tune);
}
