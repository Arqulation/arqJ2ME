/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Which screen a game was made for. Its files don't say, so it's tried for a while on a screen bigger than any phone
// had: a game made for one size draws just that much of it, in the corner or the middle, however big the screen is.
// One that fits itself to the screen draws all of it, and gets the size its pictures are for, or a common one.
// All of it goes by the game alone, so it's the same size on every machine.

#include "phone/phone.h"

#include "miniz.h"

#include <stdlib.h>

enum { WIDE = 480, HIGH = 640, FRAMES = 600, LEAST_FRAMES = 240, BUDGET = 400000 };

static const struct { int16_t width, height; } sizes[] = {
	{ 96, 65 }, { 101, 64 }, { 101, 80 }, { 120, 130 }, { 120, 146 }, { 120, 160 }, { 128, 116 }, { 128, 128 }, { 128, 149 }, { 128, 160 },
	{ 130, 130 }, { 132, 176 }, { 160, 128 }, { 176, 144 }, { 176, 182 }, { 176, 204 }, { 176, 205 }, { 176, 206 }, { 176, 208 }, { 176, 220 },
	{ 208, 208 }, { 220, 176 }, { 240, 240 }, { 240, 298 }, { 240, 299 }, { 240, 300 }, { 240, 304 }, { 240, 320 }, { 240, 400 }, { 240, 432 },
	{ 320, 240 }, { 352, 416 }, { 360, 640 },
};
enum { SIZES = sizeof(sizes) / sizeof(*sizes) };

// Whether it draws bars and bands as wide as the screen, and has a small picture in the middle. It fits itself
// to any width then, and the picture's just a title, not the size it's made for
static bool fitsWidth(const struct Drawn* d) {
	int bands = 0;
	bool middle = false;
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		bands += d->boxes[i].x0 == 0 && d->boxes[i].x1 == WIDE && d->boxes[i].y1 - d->boxes[i].y0 < HIGH ? d->boxes[i].count : 0;
		middle |= d->boxes[i].x0 && abs(d->boxes[i].x0 + d->boxes[i].x1 - WIDE) <= 2;
	}
	return bands > 1 && middle;
}

// The size with the most votes, the smaller of two; -1 when most are for a screen of any size, or there are none
static int elected(const struct Drawn* d, int* lead) {
	int votes[SIZES + 1] = { 0 };
	bool const fits = fitsWidth(d);
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		int const x0 = d->boxes[i].x0, x1 = d->boxes[i].x1, y0 = d->boxes[i].y0, y1 = d->boxes[i].y1, n = d->boxes[i].count;
		int const w = x0 && abs(x0 + x1 - WIDE) <= 1 ? x1 - x0 : x1, h = y0 && abs(y0 + y1 - HIGH) <= 1 ? y1 - y0 : y1;
		if (fits && x0 && w < x1) {
			continue;
		}
		if (w >= WIDE - 10 && h >= HIGH - 80) {
			votes[SIZES] += 2 * n;
			continue;
		}
		for (int k = 0; k < SIZES; k++) {
			int const sw = sizes[k].width, sh = sizes[k].height;
			if (w == sw && h == sh) {
				votes[k] += 4 * n;
			} else if (w == sw && h < sh) {
				votes[k] += sh - h <= 40 ? 2 * n : n;
			} else if (h == sh && w <= 2 * sw) {
				votes[k] += n;
			}
		}
	}
	int best = SIZES, next = 0;
	for (int k = 0; k < SIZES; k++) {
		if (votes[k] > votes[best] || (votes[k] == votes[best] && best < SIZES && sizes[k].width * sizes[k].height < sizes[best].width * sizes[best].height)) {
			best = k;
		}
	}
	for (int k = 0; k <= SIZES; k++) {
		next = k != best && votes[k] > next ? votes[k] : next;
	}
	*lead = votes[best] - 2 * next;
	return best < SIZES && votes[best] ? best : -1;
}

// The biggest size there's a picture just as wide as, and at least a third as high
static int pictured(const struct Package* package) {
	mz_zip_archive zip = { 0 };
	int best = -1;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return -1;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const d = malloc((size_t) about.m_uncomp_size);
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, (size_t) about.m_uncomp_size, 0) && !memcmp(d, "\x89PNG", 4)) {
			int const w = d[18] << 8 | d[19], h = d[22] << 8 | d[23];
			for (int k = 0; k < SIZES; k++) {
				bool const bigger = best < 0 || sizes[k].width > sizes[best].width || (sizes[k].width == sizes[best].width && abs(sizes[k].height - h) < abs(sizes[best].height - h));
				if (w == sizes[k].width && h * 3 >= sizes[k].height && h <= sizes[k].height && bigger) {
					best = k;
				}
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	return best;
}

// Past the questions games start with: the left soft key, then fire now and again
static uint32_t trialKeys(int frame) {
	return frame >= 200 && frame < 206 ? 1u << KEY_SOFT_LEFT : frame >= 300 && frame % 50 < 6 ? 1u << KEY_FIRE : 0;
}

// Whether the game does nothing but show one picture on this screen, whatever's pressed: "turn your phone", say
static bool still(const struct PhoneConfig* config, int size) {
	struct PhoneConfig trial = *config;
	trial.width = sizes[size].width;
	trial.height = sizes[size].height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	size_t const pixels = (size_t) (trial.width * trial.height);
	uint32_t* const first = malloc(pixels * sizeof(*first));
	bool same = phone && first;
	for (int frame = 0; frame < FRAMES && same && !phone->vm->s->exited; frame++) {
		phoneFrame(phone, &(struct PhoneInput) { .keys = trialKeys(frame) }, BUDGET);
		if (frame == LEAST_FRAMES) {
			memcpy(first, phone->state->screen, pixels * sizeof(*first));
		}
		same = frame <= LEAST_FRAMES || !memcmp(first, phone->state->screen, pixels * sizeof(*first));
	}
	phoneClose(phone);
	free(first);
	return same;
}

bool phoneSize(const struct PhoneConfig* config, int* width, int* height) {
	struct PhoneConfig trial = *config;
	trial.width = WIDE;
	trial.height = HIGH;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	struct Drawn* const drawn = calloc(1, sizeof(*drawn));
	int best = -1, lead = 0;
	bool fits = false;
	if (phone && drawn) {
		phone->drawn = drawn;
		for (int frame = 0; frame < FRAMES && !phone->vm->s->exited; frame++) {
			struct PhoneInput const in = { .keys = trialKeys(frame) };
			phoneFrame(phone, &in, BUDGET);
			if (frame >= LEAST_FRAMES && frame % 30 == 0) {
				best = elected(drawn, &lead);
				if (best >= 0 && lead > 400) {
					break;
				}
			}
		}
		best = elected(drawn, &lead);
		fits = fitsWidth(drawn);
	}
	phoneClose(phone);
	free(drawn);
	best = best < 0 && !fits ? pictured(config->package) : best;
	// (A game for an upright phone can have a picture for one that's turned, and draw it on any screen but its own. One
	// that waits for a key does so on both)
	for (int k = 0; best >= 0 && k < SIZES; k++) {
		if (sizes[best].width > sizes[best].height && sizes[k].width == sizes[best].height && sizes[k].height == sizes[best].width && still(config, best) && !still(config, k)) {
			best = k;
			break;
		}
	}
	if (best >= 0) {
		*width = sizes[best].width;
		*height = sizes[best].height;
	}
	return best >= 0;
}

// By the classes of its own a maker's phones had
enum KeyLayout phoneMaker(const struct Package* package) {
	static const struct { const char* name; enum KeyLayout layout; } makers[] = {
		{ "com/siemens/mp/", LAYOUT_SIEMENS }, { "com/motorola/", LAYOUT_MOTOROLA } };
	mz_zip_archive zip = { 0 };
	enum KeyLayout found = LAYOUT_COMMON;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return found;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && found == LAYOUT_COMMON; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size > 1 << 20 || !strstr(about.m_filename, ".class")) {
			continue;
		}
		size_t const size = (size_t) about.m_uncomp_size;
		uint8_t* const d = malloc(size + 1);
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, size, 0)) {
			for (int m = 0; m < 2; m++) {
				size_t const length = strlen(makers[m].name);
				for (size_t at = 0; at + length <= size && found == LAYOUT_COMMON; at++) {
					found = d[at] == 'c' && !memcmp(d + at, makers[m].name, length) ? makers[m].layout : found;
				}
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	return found;
}
