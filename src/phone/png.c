/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// PNG pictures, every kind the format has (ISO/IEC 15948). Phones didn't check the sums, and games have files cut
// short or with junk behind: what can be read is.

#include "phone/phone.h"

#include "miniz.h"

#include <stdlib.h>

enum { MOST_SIDE = 8192, MOST_DOTS = 1 << 24 };

static uint32_t big32(const uint8_t* p) { return (uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]; }

struct Png {
	uint32_t width, height;
	int depth, kind, samples;
	uint8_t palette[256][3], see[256];
	bool keyed;
	unsigned key[3];
	uint32_t* pixels;
	bool alpha;
	bool few;                   // a dot is one sample of 8 bits or less, and looks as colors has it
	uint32_t colors[256];
};

static unsigned sample(const struct Png* p, const uint8_t* row, uint32_t n) {
	switch (p->depth) {
	case 16: return (unsigned) (row[2 * n] << 8 | row[2 * n + 1]);
	case 8: return row[n];
	default: return row[n * (unsigned) p->depth / 8] >> (8 - p->depth - (int) (n * (unsigned) p->depth % 8)) & ((1 << p->depth) - 1);
	}
}

static uint32_t dot(struct Png* p, const uint8_t* row, uint32_t x) {
	unsigned v[4];
	for (int i = 0; i < p->samples; i++) {
		v[i] = sample(p, row, x * (uint32_t) p->samples + (uint32_t) i);
	}
	unsigned a = 255, r, g, b;
	bool const keyed = p->keyed && v[0] == p->key[0] && (p->samples < 3 || (v[1] == p->key[1] && v[2] == p->key[2]));
	if (p->kind == 3) {
		r = p->palette[v[0]][0], g = p->palette[v[0]][1], b = p->palette[v[0]][2];
		a = p->see[v[0]];
	} else {
		unsigned const most = (1u << p->depth) - 1;
		for (int i = 0; i < p->samples; i++) {
			v[i] = p->depth == 16 ? v[i] >> 8 : v[i] * 255 / most;
		}
		r = v[0];
		g = p->samples < 3 ? r : v[1];
		b = p->samples < 3 ? r : v[2];
		a = p->kind & 4 ? v[p->samples - 1] : keyed ? 0 : 255;
	}
	p->alpha |= a != 255;
	return a << 24 | r << 16 | g << 8 | b;
}

static void unfilter(uint8_t* row, const uint8_t* above, size_t stride, size_t back, int filter) {
	size_t i = 0;
	switch (filter) {
	case 1:
		for (i = back; i < stride; i++) {
			row[i] = (uint8_t) (row[i] + row[i - back]);
		}
		break;
	case 2:
		for (; above && i < stride; i++) {
			row[i] = (uint8_t) (row[i] + above[i]);
		}
		break;
	case 3:
		for (; i < stride; i++) {
			row[i] = (uint8_t) (row[i] + ((i >= back ? row[i - back] : 0) + (above ? above[i] : 0)) / 2);
		}
		break;
	case 4:
		// (With nothing on the left it's what's above, and with nothing above what's on the left)
		for (; above && i < back && i < stride; i++) {
			row[i] = (uint8_t) (row[i] + above[i]);
		}
		for (i = back; i < stride; i++) {
			int const left = row[i - back], up = above ? above[i] : 0, corner = above ? above[i - back] : 0;
			int const a = abs(up - corner), b = abs(left - corner), c = abs(left + up - 2 * corner);
			row[i] = (uint8_t) (row[i] + (a <= b && a <= c ? left : b <= c ? up : corner));
		}
		break;
	default: break;
	}
}

// A row's dots, each step after the one before
static void dots(struct Png* p, const uint8_t* row, uint32_t w, uint32_t* to, uint32_t step) {
	uint32_t all = 0xFF000000;
	if (p->few && p->depth == 8) {
		for (uint32_t x = 0; x < w; x++) {
			all &= to[x * step] = p->colors[row[x]];
		}
	} else if (p->few) {
		for (uint32_t x = 0; x < w; x++) {
			all &= to[x * step] = p->colors[sample(p, row, x)];
		}
	} else if (p->depth == 8 && (p->kind == 6 || (p->kind == 2 && !p->keyed))) {
		int const size = p->samples;
		for (uint32_t x = 0; x < w; x++, row += size) {
			all &= to[x * step] = (size == 4 ? (uint32_t) row[3] << 24 : 0xFF000000) | (uint32_t) row[0] << 16 | (uint32_t) row[1] << 8 | row[2];
		}
	} else {
		for (uint32_t x = 0; x < w; x++) {
			to[x * step] = dot(p, row, x);
		}
	}
	p->alpha |= all != 0xFF000000;
}

// One pass's rows, every dx by dy dots from x0, y0; false when the data ends first
static bool pass(struct Png* p, uint8_t** at, uint8_t* end, uint32_t x0, uint32_t y0, uint32_t dx, uint32_t dy) {
	uint32_t const w = (p->width - x0 + dx - 1) / dx, h = (p->height - y0 + dy - 1) / dy;
	if (p->width <= x0 || p->height <= y0) {
		return true;
	}
	size_t const bits = (size_t) p->samples * (size_t) p->depth, stride = (w * bits + 7) / 8, back = (bits + 7) / 8;
	const uint8_t* above = NULL;
	for (uint32_t y = 0; y < h; y++) {
		if ((size_t) (end - *at) < stride + 1) {
			return false;
		}
		uint8_t* const row = *at + 1;
		unfilter(row, above, stride, back, **at);
		dots(p, row, w, p->pixels + (y0 + y * dy) * p->width + x0, dx);
		above = row;
		*at += stride + 1;
	}
	return true;
}

// The dots' data, unpacked as far as it goes
static uint8_t* inflated(const uint8_t* packed, size_t size, size_t room, size_t* got) {
	uint8_t* const out = malloc(room);
	tinfl_decompressor* const d = malloc(sizeof(*d));
	*got = 0;
	if (out && d && size > 2) {
		// (The two bytes before it aren't checked, nor the sum after)
		tinfl_init(d);
		size_t in = size - 2, made = room;
		tinfl_decompress(d, packed + 2, &in, out, out, &made, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
		*got = made;
	}
	free(d);
	return out;
}

uint32_t* phonePng(const uint8_t* data, size_t size, int* width, int* height, bool* alpha) {
	static const uint8_t mark[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	struct Png p = { 0 };
	if (size < 33 || memcmp(data, mark, 8) || memcmp(data + 12, "IHDR", 4)) {
		return NULL;
	}
	p.width = big32(data + 16);
	p.height = big32(data + 20);
	p.depth = data[24];
	p.kind = data[25];
	static const uint8_t samples[7] = { 1, 0, 3, 1, 2, 0, 4 };
	p.samples = p.kind < 7 ? samples[p.kind] : 0;
	if (!p.width || !p.height || p.width > MOST_SIDE || p.height > MOST_SIDE || p.width * p.height > MOST_DOTS || !p.samples ||
		(p.depth != 1 && p.depth != 2 && p.depth != 4 && p.depth != 8 && p.depth != 16) || (p.depth < 8 && p.kind != 0 && p.kind != 3) ||
		(p.depth == 16 && p.kind == 3)) {
		return NULL;
	}
	memset(p.see, 255, sizeof(p.see));
	uint8_t* const packed = malloc(size);
	size_t length = 0;
	for (size_t at = 33; packed && at + 8 <= size;) {
		size_t const says = big32(data + at), has = says < size - at - 8 ? says : size - at - 8;
		const uint8_t* const chunk = data + at + 8;
		const char* const name = (const char*) data + at + 4;
		if (!memcmp(name, "IDAT", 4)) {
			memcpy(packed + length, chunk, has);
			length += has;
		} else if (!memcmp(name, "PLTE", 4)) {
			memcpy(p.palette, chunk, has < 768 ? has : 768);
		} else if (!memcmp(name, "tRNS", 4)) {
			if (p.kind == 3) {
				memcpy(p.see, chunk, has < 256 ? has : 256);
			} else if (has >= 2u * (unsigned) p.samples && p.samples != 2 && p.samples != 4) {
				p.keyed = true;
				for (int i = 0; i < p.samples; i++) {
					p.key[i] = (unsigned) (chunk[2 * i] << 8 | chunk[2 * i + 1]);
				}
			}
		} else if (!memcmp(name, "IEND", 4)) {
			break;
		}
		at += 12 + has;
	}
	if (p.samples == 1 && p.depth <= 8) {
		for (unsigned i = 0; i < 1u << p.depth; i++) {
			uint8_t const only = (uint8_t) (i << (8 - p.depth));
			p.colors[i] = dot(&p, &only, 0);
		}
		p.few = true;
		p.alpha = false;   // (what's in the picture says)
	}
	size_t const room = ((size_t) p.width * (size_t) p.samples * (size_t) p.depth / 8 + 2) * p.height * 2 + 64;
	size_t got = 0;
	uint8_t* const rows = packed ? inflated(packed, length, room, &got) : NULL;
	p.pixels = rows && got ? calloc((size_t) p.width * p.height, sizeof(*p.pixels)) : NULL;
	if (p.pixels) {
		uint8_t* at = rows;
		bool whole = true;
		if (data[28]) {
			static const uint8_t passes[7][4] = { { 0, 0, 8, 8 }, { 4, 0, 8, 8 }, { 0, 4, 4, 8 }, { 2, 0, 4, 4 }, { 0, 2, 2, 4 }, { 1, 0, 2, 2 }, { 0, 1, 1, 2 } };
			for (int i = 0; i < 7 && whole; i++) {
				whole = pass(&p, &at, rows + got, passes[i][0], passes[i][1], passes[i][2], passes[i][3]);
			}
		} else {
			whole = pass(&p, &at, rows + got, 0, 0, 1, 1);
		}
		p.alpha |= !whole;   // (what's missing is see-through)
	}
	free(rows);
	free(packed);
	*width = (int) p.width;
	*height = (int) p.height;
	*alpha = p.alpha;
	return p.pixels;
}
