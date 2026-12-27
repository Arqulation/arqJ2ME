/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The two kinds of picture phones read without having to: Windows' BMP, with nothing packed or in run lengths, and GIF,
// of which only the first frame shows. A file cut short shows as far as it goes.

#include "phone/phone.h"

#include <stdlib.h>

enum { MOST_SIDE = 4096, MOST_DOTS = 1 << 24 };

static uint32_t two(const uint8_t* p) { return p[0] | (uint32_t) p[1] << 8; }
static uint32_t four(const uint8_t* p) { return two(p) | two(p + 2) << 16; }
static bool fits(int64_t width, int64_t height) { return width > 0 && height > 0 && width <= MOST_SIDE && height <= MOST_SIDE && width * height <= MOST_DOTS; }

// --- BMP

enum { PLAIN, RUNS_8, RUNS_4, MASKS };

// A color's part from the bits of a dot that its mask has, as 8 bits
static uint32_t masked(uint32_t dot, uint32_t mask) {
	if (!mask) {
		return 0;
	}
	int const shift = __builtin_ctz(mask);
	uint32_t const most = mask >> shift;
	return (uint32_t) (((uint64_t) ((dot & mask) >> shift) * 255 + most / 2) / most);
}

// Dots by run lengths, 4 or 8 bits each, lines from the bottom up
static void runs(const uint8_t* at, const uint8_t* end, int bits, const uint32_t* colors, uint32_t* out, int width, int height) {
	int x = 0, y = 0;
	while (end - at >= 2 && y < height) {
		int const count = at[0], value = at[1];
		at += 2;
		if (count) {
			for (int i = 0; i < count; i++, x++) {
				if (x < width) {
					out[(size_t) (height - 1 - y) * (size_t) width + (size_t) x] = colors[bits == 8 ? value : i & 1 ? value & 15 : value >> 4];
				}
			}
		} else if (value == 0) {
			x = 0;
			y++;
		} else if (value == 1) {
			return;
		} else if (value == 2) {
			if (end - at < 2) {
				return;
			}
			x += at[0];
			y += at[1];
			at += 2;
		} else {
			int const bytes = bits == 8 ? value : (value + 1) / 2;
			for (int i = 0; i < value && (bits == 8 ? i : i / 2) < end - at; i++, x++) {
				if (x < width) {
					out[(size_t) (height - 1 - y) * (size_t) width + (size_t) x] = colors[bits == 8 ? at[i] : i & 1 ? at[i / 2] & 15 : at[i / 2] >> 4];
				}
			}
			at += end - at < bytes + (bytes & 1) ? end - at : bytes + (bytes & 1);
		}
	}
}

uint32_t* phoneBmp(const uint8_t* data, size_t size, int* width, int* height) {
	if (size < 54 || data[0] != 'B' || data[1] != 'M') {
		return NULL;
	}
	uint32_t const start = four(data + 10), header = four(data + 14);
	bool const old = header == 12;
	if ((!old && header < 40) || header > size - 14) {
		return NULL;
	}
	int64_t const w = old ? (int64_t) two(data + 18) : (int32_t) four(data + 18);
	int64_t h = old ? (int64_t) two(data + 20) : (int32_t) four(data + 22);
	bool const down = h < 0;            // its lines are from the top
	h = down ? -h : h;
	uint32_t const bits = two(data + (old ? 24 : 28)), packing = old ? PLAIN : four(data + 30);
	bool const listed = bits == 1 || bits == 4 || bits == 8;
	if (!fits(w, h) || (!listed && bits != 16 && bits != 24 && bits != 32) || packing > MASKS || (packing == MASKS && bits != 16 && bits != 32) ||
			(packing == RUNS_8 && bits != 8) || (packing == RUNS_4 && bits != 4)) {
		return NULL;
	}
	uint32_t* const out = malloc((size_t) (w * h) * sizeof(*out));
	if (!out) {
		return NULL;
	}
	uint32_t colors[256];
	size_t const each = old ? 3 : 4, list = 14 + (size_t) header;
	uint32_t const says = old ? 0 : four(data + 46), known = !listed ? 0 : says && says < 1u << bits ? says : 1u << bits;
	for (size_t i = 0; i < 256; i++) {
		const uint8_t* const c = data + list + i * each;
		colors[i] = i < known && list + (i + 1) * each <= size ? 0xFF000000 | (uint32_t) c[2] << 16 | (uint32_t) c[1] << 8 | c[0] : 0xFF000000;
	}
	uint32_t masks[3] = { bits == 16 ? 0x7C00 : 0xFF0000, bits == 16 ? 0x3E0 : 0xFF00, bits == 16 ? 0x1F : 0xFF };
	for (size_t i = 0; packing == MASKS && i < 3 && 54 + i * 4 + 4 <= size; i++) {
		masks[i] = four(data + 54 + i * 4);
	}
	for (int64_t i = 0; i < w * h; i++) {
		out[i] = packing == RUNS_8 || packing == RUNS_4 ? colors[0] : 0xFF000000;
	}
	size_t const from = start < size ? start : size, stride = ((size_t) w * bits + 31) / 32 * 4;
	if (packing == RUNS_8 || packing == RUNS_4) {
		runs(data + from, data + size, (int) bits, colors, out, (int) w, (int) h);
	}
	for (size_t y = 0; (packing == PLAIN || packing == MASKS) && y < (size_t) h && y * stride < size - from; y++) {
		const uint8_t* const line = data + from + y * stride;
		size_t const there = size - from - y * stride;
		uint32_t* const to = out + (down ? y : (size_t) h - 1 - y) * (size_t) w;
		for (size_t x = 0; x < (size_t) w && (x * bits + bits + 7) / 8 <= there; x++) {
			const uint8_t* const p = line + x * bits / 8;
			if (listed) {
				to[x] = colors[*p >> (8 - bits - x * bits % 8) & ((1u << bits) - 1)];
			} else if (bits == 24) {
				to[x] = 0xFF000000 | (uint32_t) p[2] << 16 | (uint32_t) p[1] << 8 | p[0];
			} else {
				uint32_t const dot = bits == 16 ? two(p) : four(p);
				to[x] = 0xFF000000 | masked(dot, masks[0]) << 16 | masked(dot, masks[1]) << 8 | masked(dot, masks[2]);
			}
		}
	}
	*width = (int) w;
	*height = (int) h;
	return out;
}

// --- GIF

// The bytes of a chain of blocks, one after the other
struct Chain { const uint8_t *at, *end; int left; };

static int next(struct Chain* c) {
	if (!c->left) {
		if (c->at >= c->end || !*c->at) {
			return -1;
		}
		c->left = *c->at++;
	}
	if (c->at >= c->end) {
		return -1;
	}
	c->left--;
	return *c->at++;
}

// One dot after another, by codes that stand for strings of them (LZW)
static void strings(struct Chain* c, int least, uint8_t* dots, size_t count) {
	enum { CODES = 4096 };
	uint16_t before[CODES];
	uint8_t last[CODES], stack[CODES];
	int const clear = 1 << least;
	int codes = clear + 2, wide = least + 1, old = -1, have = 0;
	uint8_t first = 0;
	uint32_t bits = 0;
	size_t at = 0;
	for (int i = 0; i < clear; i++) {
		before[i] = CODES;
		last[i] = (uint8_t) i;
	}
	while (at < count) {
		while (have < wide) {
			int const byte = next(c);
			if (byte < 0) {
				return;
			}
			bits |= (uint32_t) byte << have;
			have += 8;
		}
		int const code = (int) (bits & ((1u << wide) - 1));
		bits >>= wide;
		have -= wide;
		if (code == clear) {
			codes = clear + 2;
			wide = least + 1;
			old = -1;
			continue;
		}
		if (code == clear + 1 || code > codes || (old < 0 && code > clear) || (code == codes && codes == CODES)) {
			return;
		}
		int n = 0, now = code;
		if (code == codes) {            // the last string and its own first dot again
			stack[n++] = first;
			now = old;
		}
		for (; now >= clear && n < CODES - 1; now = before[now]) {
			stack[n++] = last[now];
		}
		first = last[now];
		stack[n++] = first;
		while (n && at < count) {
			dots[at++] = stack[--n];
		}
		if (old >= 0 && codes < CODES) {
			before[codes] = (uint16_t) old;
			last[codes++] = first;
			wide += codes == 1 << wide && wide < 12;
		}
		old = code;
	}
}

uint32_t* phoneGif(const uint8_t* data, size_t size, int* width, int* height, bool* alpha) {
	if (size < 13 || memcmp(data, "GIF8", 4) || (data[4] != '7' && data[4] != '9') || data[5] != 'a') {
		return NULL;
	}
	int const w = (int) two(data + 6), h = (int) two(data + 8);
	const uint8_t* const end = data + size;
	const uint8_t* at = data + 13;
	const uint8_t* colors = NULL;
	int known = 0, clear = -1;
	if (data[10] & 0x80) {
		colors = at;
		known = 2 << (data[10] & 7);
		at += end - at < known * 3 ? end - at : known * 3;
	}
	while (end - at >= 2 && *at == 0x21) {       // what's said about the picture first
		if (at[1] == 0xF9 && end - at >= 8 && at[2] >= 4) {
			clear = at[3] & 1 ? at[6] : -1;
		}
		for (at += 2; at < end && *at; at += end - at <= *at ? end - at : *at + 1) {}
		at += at < end;
	}
	if (!fits(w, h) || end - at < 11 || *at != 0x2C) {
		return NULL;
	}
	int const x0 = (int) two(at + 1), y0 = (int) two(at + 3), fw = (int) two(at + 5), fh = (int) two(at + 7), how = at[9];
	at += 10;
	if (how & 0x80) {
		colors = at;
		known = 2 << (how & 7);
		at += end - at < known * 3 ? end - at : known * 3;
	}
	int const least = at < end ? *at++ : 0;
	if (!fits(fw, fh) || !colors || least < 2 || least > 8) {
		return NULL;
	}
	uint32_t* const out = calloc((size_t) w * (size_t) h, sizeof(*out));
	uint8_t* const dots = malloc((size_t) fw * (size_t) fh);
	if (!out || !dots) {
		free(out);
		free(dots);
		return NULL;
	}
	memset(dots, clear >= 0 ? clear : 0, (size_t) fw * (size_t) fh);
	struct Chain chain = { at, end, 0 };
	strings(&chain, least, dots, (size_t) fw * (size_t) fh);
	*alpha = clear >= 0 || x0 || y0 || fw < w || fh < h;
	// Its lines come in order, or every eighth, those between them, and so on
	static const uint8_t begin[] = { 0, 4, 2, 1 }, step[] = { 8, 8, 4, 2 };
	int y = 0, pass = 0;
	for (int line = 0; line < fh; line++) {
		if (how & 0x40) {
			while (y >= fh && pass < 3) {
				y = begin[++pass];
			}
		} else {
			y = line;
		}
		for (int x = 0; x < fw && y + y0 < h && x + x0 < w; x++) {
			int const dot = dots[(size_t) line * (size_t) fw + (size_t) x];
			if (dot != clear) {
				const uint8_t* const c = dot < known && end - colors >= dot * 3 + 3 ? colors + dot * 3 : (const uint8_t*) "\0\0";
				out[(size_t) (y + y0) * (size_t) w + (size_t) (x + x0)] = 0xFF000000 | (uint32_t) c[0] << 16 | (uint32_t) c[1] << 8 | c[2];
			}
		}
		y += how & 0x40 ? step[pass] : 0;
	}
	free(dots);
	*width = w;
	*height = h;
	return out;
}
