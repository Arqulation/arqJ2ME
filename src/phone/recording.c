/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "phone/phone.h"

#include <stdlib.h>
#include <string.h>

enum { MOST = 3 << 19, ROOM = 1 << 13 };   // samples kept: 36 s at 44.1 kHz. A longer one is kept at half the rate, or a quarter

size_t pastTags(const uint8_t* data, size_t size) {
	size_t at = 0;
	while (size - at >= 10 && !memcmp(data + at, "ID3", 3)) {
		size_t const tag = 10 + ((size_t) (data[at + 6] & 127) << 21 | (size_t) (data[at + 7] & 127) << 14 | (size_t) (data[at + 8] & 127) << 7 | (data[at + 9] & 127));
		if (tag >= size - at) {
			return size;
		}
		at += tag;
	}
	return at;
}

bool keepSound(struct Recording* r, const int16_t* pcm, int count, int channels, int rate) {
	if (!r->out) {
		*r = (struct Recording) { .out = malloc((MOST + ROOM) * sizeof(*r->out)), .rate = rate, .each = 1 };
	}
	if (!r->out || count > ROOM) {
		return false;
	}
	for (int i = 0; i < count; i++) {
		r->sum += channels == 2 ? (pcm[2 * i] + pcm[2 * i + 1]) / 2 : pcm[i];
		if (++r->summed >= r->each) {
			r->out[r->count++] = (int16_t) (r->sum / r->summed);
			r->sum = r->summed = 0;
		}
	}
	if (r->count >= MOST) {
		if (r->each == 4) {
			return false;
		}
		for (size_t i = 0; i < r->count / 2; i++) {
			r->out[i] = (int16_t) ((r->out[2 * i] + r->out[2 * i + 1]) / 2);
		}
		r->count /= 2;
		r->each *= 2;
	}
	return true;
}

bool keptSound(struct Recording* r, struct Tune* tune) {
	if (!r->count) {
		free(r->out);
		return false;
	}
	int const rate = r->rate / r->each;
	*tune = (struct Tune) { .data = (uint8_t*) r->out, .size = r->count * 2, .recorded = true, .rate = rate,
		.ms = (int32_t) ((uint64_t) r->count * 1000 / (unsigned) rate) };
	return true;
}
