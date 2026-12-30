/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// GSM's first speech codec (06.10, "full rate"), as WAVE files hold it: two frames of 260 bits in 65 bytes, the lowest bit
// first. Every step rounds as the standard says, so what comes out is the same everywhere.

#include "phone.h"
#include <string.h>

enum { SPEECH = 160, PART = 40, BEHIND = 120 };

struct Gsm {
	int before[8];                    // the last frame's log area ratios
	int16_t past[BEHIND + SPEECH];    // the excitation, and what came before it
	int delays[9], lag, last;
};

static int fit(int v) {
	return v < -32768 ? -32768 : v > 32767 ? 32767 : v;
}

static int times(int a, int b) {
	return fit((a * b + 16384) >> 15);
}

static int bits(const uint8_t* data, int* at, int count) {
	int v = 0;
	for (int i = 0; i < count; i++, ++*at) {
		v |= (data[*at >> 3] >> (*at & 7) & 1) << i;
	}
	return v;
}

// A step of the ratios, as the reflection it stands for
static int reflection(int v) {
	int const size = v < 0 ? fit(-v) : v, r = size < 11059 ? size << 1 : size < 20070 ? size + 11059 : fit((size >> 2) + 26112);
	return v < 0 ? -r : r;
}

static void frame(struct Gsm* g, const uint8_t* data, int* at, int16_t* out) {
	static const int widths[8] = { 6, 6, 5, 5, 4, 4, 3, 3 }, least[8] = { -32, -32, -16, -16, -8, -8, -4, -4 },
		offsets[8] = { 0, 0, 2048, -2560, 94, -1792, -341, -1144 }, slopes[8] = { 13107, 13107, 13107, 13107, 19223, 17476, 31454, 29708 };
	static const int gains[4] = { 3277, 11469, 21299, 32767 }, sizes[8] = { 18431, 20479, 22527, 24575, 26623, 28671, 30719, 32767 };
	int now[8];
	for (int i = 0; i < 8; i++) {
		int const v = times(slopes[i], fit((bits(data, at, widths[i]) + least[i]) * 1024 - offsets[i] * 2));
		now[i] = fit(v + v);
	}
	for (int part = 0; part < 4; part++) {
		int const lag = bits(data, at, 7), gain = gains[bits(data, at, 2)], grid = bits(data, at, 2), top = bits(data, at, 6);
		int exponent = top > 15 ? (top >> 3) - 1 : 0, mantissa = top - exponent * 8;
		if (!mantissa) {
			exponent = -4;
			mantissa = 7;
		} else {
			while (mantissa <= 7) {
				mantissa = mantissa << 1 | 1;
				exponent--;
			}
			mantissa -= 8;
		}
		int const down = 6 - exponent, half = down ? 1 << (down - 1) : 0;
		int pulses[PART] = { 0 };
		for (int i = 0; i < 13; i++) {
			pulses[grid + 3 * i] = fit(times(sizes[mantissa], (2 * bits(data, at, 3) - 7) * 4096) + half) >> down;
		}
		g->lag = lag < 40 || lag > 120 ? g->lag : lag;
		int16_t* const to = g->past + BEHIND + part * PART;
		for (int i = 0; i < PART; i++) {
			to[i] = (int16_t) fit(pulses[i] + times(gain, to[i - g->lag]));
		}
	}
	int reflections[8] = { 0 };
	for (int i = 0; i < SPEECH; i++) {
		if (i == 0 || i == 13 || i == 27 || i == 40) {
			for (int k = 0; k < 8; k++) {
				int const a = g->before[k], b = now[k];
				reflections[k] = reflection(i == 0 ? fit(fit((a >> 2) + (b >> 2)) + (a >> 1)) : i == 13 ? fit((a >> 1) + (b >> 1)) : i == 27 ? fit(fit((a >> 2) + (b >> 2)) + (b >> 1)) : b);
			}
		}
		int v = g->past[BEHIND + i];
		for (int k = 7; k >= 0; k--) {
			v = fit(v - times(reflections[k], g->delays[k]));
			g->delays[k + 1] = fit(g->delays[k] + times(reflections[k], v));
		}
		g->delays[0] = v;
		g->last = fit(v + times(g->last, 28180));
		out[i] = (int16_t) (fit(g->last * 2) & ~7);
	}
	memcpy(g->before, now, sizeof(now));
	memmove(g->past, g->past + SPEECH, BEHIND * sizeof(*g->past));
}

size_t phoneGsm(const uint8_t* data, size_t size, int16_t* out) {
	struct Gsm g = { .lag = 40 };
	size_t count = 0;
	for (; size >= GSM_BYTES; data += GSM_BYTES, size -= GSM_BYTES) {
		int at = 0;
		frame(&g, data, &at, out + count);
		frame(&g, data, &at, out + count + SPEECH);
		count += GSM_SAMPLES;
	}
	return count;
}
