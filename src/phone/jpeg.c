/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// JPEG pictures, the baseline kind (ITU-T T.81): sequential, 8 bits, Huffman codes. All in whole numbers, so every
// machine makes the same dots. A file cut short shows as far as it goes.

#include "phone/phone.h"

#include <stdlib.h>

enum { MOST_SIDE = 4096, MOST_DOTS = 1 << 24 };

struct Codes {
	uint8_t values[256];
	int32_t last[17], offset[17];       // for each length: one past its last code, and codes to places in values
	bool there;
};

struct Part {
	int id, across, down;               // how many blocks a group has of it
	int quant, dc, ac, before;
	uint32_t stride, rows;
	uint8_t* dots;
};

struct Jpeg {
	const uint8_t *at, *end;
	uint32_t bits;
	int have;
	bool over;
	uint16_t quant[4][64];              // in the file's zigzag order
	struct Codes codes[2][4];
	struct Part parts[3];
	int count, width, height, across, down, restart;
};

static const uint8_t zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};

static int bit(struct Jpeg* j) {
	if (!j->have) {
		if (j->at >= j->end || (j->at[0] == 0xFF && (j->at + 1 >= j->end || j->at[1] != 0))) {
			j->over = true;     // (a marker, or the end)
			return 0;
		}
		j->bits = *j->at;
		j->at += *j->at == 0xFF ? 2 : 1;
		j->have = 8;
	}
	return (int) (j->bits >> --j->have & 1);
}

static int value(struct Jpeg* j, int size) {
	int v = 0;
	for (int i = 0; i < size; i++) {
		v = v << 1 | bit(j);
	}
	return size && v < 1 << (size - 1) ? v - (1 << size) + 1 : v;
}

static int code(struct Jpeg* j, const struct Codes* c) {
	int32_t v = 0;
	for (int length = 1; length <= 16; length++) {
		v = v << 1 | bit(j);
		if (v < c->last[length]) {
			return c->values[(v + c->offset[length]) & 255];
		}
	}
	j->over = true;
	return 0;
}

// cos((2x + 1)u pi / 16) / 2, the first row's over the root of 2, times 8192
static const int16_t waves[8][8] = {
	{ 2896, 2896, 2896, 2896, 2896, 2896, 2896, 2896 },
	{ 4017, 3406, 2276, 799, -799, -2276, -3406, -4017 },
	{ 3784, 1567, -1567, -3784, -3784, -1567, 1567, 3784 },
	{ 3406, -799, -4017, -2276, 2276, 4017, 799, -3406 },
	{ 2896, -2896, -2896, 2896, 2896, -2896, -2896, 2896 },
	{ 2276, -4017, 799, 3406, -3406, -799, 4017, -2276 },
	{ 1567, -3784, 3784, -1567, -1567, 3784, -3784, 1567 },
	{ 799, -2276, 3406, -4017, 4017, -3406, 2276, -799 },
};

static uint8_t within(int32_t v) { return (uint8_t) (v < 0 ? 0 : v > 255 ? 255 : v); }

static void block(struct Jpeg* j, struct Part* p, uint8_t* to) {
	int32_t in[64] = { 0 }, half[64];
	const uint16_t* const quant = j->quant[p->quant];
	p->before += value(j, code(j, &j->codes[0][p->dc]) & 15);
	p->before = p->before < -32768 ? -32768 : p->before > 32767 ? 32767 : p->before;
	in[0] = p->before * quant[0];
	int rows = 1;
	for (int i = 1; i < 64 && !j->over; i++) {
		int const c = code(j, &j->codes[1][p->ac]), size = c & 15;
		i += c >> 4;
		if (!size && c != 0xF0) {
			break;
		}
		if (size && i < 64) {
			in[zigzag[i]] = value(j, size) * quant[i];
			rows = zigzag[i] / 8 >= rows ? zigzag[i] / 8 + 1 : rows;
		}
	}
	for (int i = 0; i < 64; i++) {
		in[i] = in[i] < -32768 ? -32768 : in[i] > 32767 ? 32767 : in[i];
	}
	for (int y = 0; y < 8; y++) {
		for (int x = 0; x < 8; x++) {
			int64_t sum = 0;
			for (int u = 0; u < 8 && y < rows; u++) {
				sum += (int64_t) in[y * 8 + u] * waves[u][x];
			}
			half[y * 8 + x] = (int32_t) ((sum + 512) >> 10);
		}
	}
	for (int x = 0; x < 8; x++) {
		for (int y = 0; y < 8; y++) {
			int64_t sum = 0;
			for (int v = 0; v < rows; v++) {
				sum += (int64_t) half[v * 8 + x] * waves[v][y];
			}
			to[(uint32_t) y * p->stride + (uint32_t) x] = within((int32_t) ((sum + (1 << 15)) >> 16) + 128);
		}
	}
}

static void scan(struct Jpeg* j) {
	int left = j->restart;
	for (int y = 0; y < j->down; y++) {
		for (int x = 0; x < j->across; x++) {
			if (j->restart && !left--) {
				// To the marker, and past it
				j->have = 0;
				while (j->at + 1 < j->end && !(j->at[0] == 0xFF && j->at[1] >= 0xD0 && j->at[1] <= 0xD7)) {
					j->at++;
				}
				j->at += j->at + 1 < j->end ? 2 : 0;
				j->over = false;
				j->parts[0].before = j->parts[1].before = j->parts[2].before = 0;
				left = j->restart - 1;
			}
			for (int i = 0; i < j->count; i++) {
				struct Part* const p = &j->parts[i];
				for (int k = 0; k < p->across * p->down && !j->over; k++) {
					block(j, p, p->dots + (uint32_t) (y * p->down + k / p->across) * 8 * p->stride + (uint32_t) (x * p->across + k % p->across) * 8);
				}
			}
			if (j->over && !j->restart) {
				return;
			}
		}
	}
}

static bool tables(struct Jpeg* j, const uint8_t* d, size_t size) {
	while (size >= 17) {
		struct Codes* const c = &j->codes[d[0] >> 4 & 1][d[0] & 3];
		int32_t next = 0, count = 0;
		for (int i = 1; i <= 16; i++) {
			c->offset[i] = count - next;
			next += d[i];
			count += d[i];
			c->last[i] = next;
			next <<= 1;
		}
		if (count > 256 || (size_t) count > size - 17) {
			return false;
		}
		memcpy(c->values, d + 17, (size_t) count);
		c->there = true;
		d += 17 + count;
		size -= 17 + (size_t) count;
	}
	return true;
}

static bool frame(struct Jpeg* j, const uint8_t* d, size_t size) {
	if (size < 6 || d[0] != 8 || j->count || (d[5] != 1 && d[5] != 3) || size < 6 + 3u * d[5]) {
		return false;
	}
	j->height = d[1] << 8 | d[2];
	j->width = d[3] << 8 | d[4];
	if (!j->width || !j->height || j->width > MOST_SIDE || j->height > MOST_SIDE || j->width * j->height > MOST_DOTS) {
		return false;
	}
	int wide = 1, high = 1;
	for (int i = 0; i < d[5]; i++) {
		struct Part* const p = &j->parts[i];
		p->id = d[6 + 3 * i];
		p->across = d[5] == 1 ? 1 : d[7 + 3 * i] >> 4;
		p->down = d[5] == 1 ? 1 : d[7 + 3 * i] & 15;
		p->quant = d[8 + 3 * i] & 3;
		if (p->across < 1 || p->across > 4 || p->down < 1 || p->down > 4) {
			return false;
		}
		wide = p->across > wide ? p->across : wide;
		high = p->down > high ? p->down : high;
	}
	j->across = (j->width + 8 * wide - 1) / (8 * wide);
	j->down = (j->height + 8 * high - 1) / (8 * high);
	j->count = d[5];
	for (int i = 0; i < j->count; i++) {
		struct Part* const p = &j->parts[i];
		if (wide % p->across || high % p->down) {
			return false;
		}
		p->stride = (uint32_t) (j->across * p->across * 8);
		p->rows = (uint32_t) (j->down * p->down * 8);
		p->dots = malloc((size_t) p->stride * p->rows);
		if (!p->dots) {
			return false;
		}
		memset(p->dots, 128, (size_t) p->stride * p->rows);
	}
	return true;
}

static bool start(struct Jpeg* j, const uint8_t* d, size_t size) {
	if (!j->count || size < 1 || d[0] != j->count || size < 1 + 2u * d[0]) {
		return false;       // (one scan with every part in it: what phones' files have)
	}
	for (int i = 0; i < j->count; i++) {
		struct Part* const p = &j->parts[i];
		p->dc = d[2 + 2 * i] >> 4 & 3;
		p->ac = d[2 + 2 * i] & 3;
		if (d[1 + 2 * i] != p->id || !j->codes[0][p->dc].there || !j->codes[1][p->ac].there) {
			return false;
		}
	}
	return true;
}

static uint32_t* colors(const struct Jpeg* j) {
	uint32_t* const out = malloc((size_t) j->width * (size_t) j->height * sizeof(*out));
	if (!out) {
		return NULL;
	}
	uint32_t wide = 0, high = 0;
	for (int i = 0; i < j->count; i++) {
		wide = j->parts[i].stride > wide ? j->parts[i].stride : wide;
		high = j->parts[i].rows > high ? j->parts[i].rows : high;
	}
	for (uint32_t y = 0; y < (uint32_t) j->height; y++) {
		for (uint32_t x = 0; x < (uint32_t) j->width; x++) {
			int32_t v[3] = { 0, 128, 128 };
			for (int i = 0; i < j->count; i++) {
				const struct Part* const p = &j->parts[i];
				v[i] = p->dots[y * p->rows / high * p->stride + x * p->stride / wide];
			}
			int32_t const l = (v[0] << 16) + 32768, b = v[1] - 128, r = v[2] - 128;
			out[y * (uint32_t) j->width + x] = 0xFF000000u | (uint32_t) within((l + 91881 * r) >> 16) << 16 |
				(uint32_t) within((l - 22554 * b - 46802 * r) >> 16) << 8 | within((l + 116130 * b) >> 16);
		}
	}
	return out;
}

uint32_t* phoneJpeg(const uint8_t* data, size_t size, int* width, int* height) {
	if (size < 4 || data[0] != 0xFF || data[1] != 0xD8) {
		return NULL;
	}
	struct Jpeg* const j = calloc(1, sizeof(*j));
	uint32_t* out = NULL;
	bool good = j;
	for (size_t at = 2; good && !out && at + 4 <= size;) {
		if (data[at] != 0xFF || data[at + 1] == 0xFF || data[at + 1] == 0) {
			at++;
			continue;
		}
		int const kind = data[at + 1];
		size_t const says = (size_t) (data[at + 2] << 8 | data[at + 3]), length = says < 2 ? 0 : says - 2 < size - at - 4 ? says - 2 : size - at - 4;
		const uint8_t* const d = data + at + 4;
		at += 4 + length;
		switch (kind) {
		case 0xC0: case 0xC1:
			good = frame(j, d, length);
			break;
		case 0xC4:
			good = tables(j, d, length);
			break;
		case 0xDB:
			for (size_t i = 0; i < length;) {
				int const wide = d[i] >> 4 ? 2 : 1, number = d[i] & 3;
				if (length - i < 1 + 64u * (unsigned) wide) {
					break;
				}
				for (int k = 0; k < 64; k++) {
					j->quant[number][k] = (uint16_t) (wide == 2 ? d[i + 1 + 2 * (size_t) k] << 8 | d[i + 2 + 2 * (size_t) k] : d[i + 1 + (size_t) k]);
				}
				i += 1 + 64u * (unsigned) wide;
			}
			break;
		case 0xDD:
			j->restart = length >= 2 ? d[0] << 8 | d[1] : 0;
			break;
		case 0xDA:
			good = start(j, d, length);
			if (good) {
				j->at = data + at;
				j->end = data + size;
				scan(j);
				out = colors(j);
				good = out;
			}
			break;
		case 0xC2: case 0xC3: case 0xC5: case 0xC6: case 0xC7: case 0xC9: case 0xCA: case 0xCB: case 0xCD: case 0xCE: case 0xCF: case 0xD9:
			good = false;
			break;
		default:
			break;
		}
	}
	if (j) {
		*width = j->width;
		*height = j->height;
		for (int i = 0; i < 3; i++) {
			free(j->parts[i].dots);
		}
	}
	free(j);
	return out;
}
