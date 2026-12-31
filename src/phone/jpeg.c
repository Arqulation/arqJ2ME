/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// JPEG pictures (ITU-T T.81): sequential and progressive, 8 bits, Huffman codes. All in whole numbers, so every machine
// makes the same dots. A file cut short shows as far as it goes.

#include "phone/phone.h"

#include <stdlib.h>

enum { MOST_SIDE = 4096, MOST_DOTS = 1 << 24, MOST_SCANS = 100 };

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
	int16_t* waves;                     // the blocks' 64 numbers each, kept when they come in several scans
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
	struct Part* in[3];                 // the parts this scan has
	int inCount, scans;
	bool progressive;
	int first, last, high, low;         // which of the 64 the scan has, and which bits of them
	int32_t empty;                      // how many more blocks have nothing in this scan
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

// The 64 numbers' waves as dots; the rows from "rows" on are all 0
static void dots(const struct Part* p, int32_t* in, int rows, uint8_t* to) {
	uint32_t size = 0, waved = 0;
	for (int i = 0; i < 64; i++) {
		in[i] = in[i] < -32768 ? -32768 : in[i] > 32767 ? 32767 : in[i];
		size += (uint32_t) (in[i] < 0 ? -in[i] : in[i]);
	}
	waved = size - (uint32_t) (in[0] < 0 ? -in[0] : in[0]);
	if (!waved) {   // (one shade)
		uint8_t const shade = within((int32_t) (((int64_t) ((in[0] * 2896 + 512) >> 10) * 2896 + (1 << 15)) >> 16) + 128);
		for (uint32_t y = 0; y < 8; y++) {
			memset(to + y * p->stride, shade, 8);
		}
		return;
	}
	int32_t half[64];
	for (int y = 0; y < rows; y++) {
		int32_t sums[8] = { 0 };   // (8 times 32768 times 4017 fits)
		for (int u = 0; u < 8; u++) {
			int32_t const v = in[y * 8 + u];
			if (v) {
				for (int x = 0; x < 8; x++) {
					sums[x] += v * waves[u][x];
				}
			}
		}
		for (int x = 0; x < 8; x++) {
			half[y * 8 + x] = (sums[x] + 512) >> 10;
		}
	}
	if (size < 130000) {   // (each half is under 4 times its row's, so these sums fit as well)
		for (int y = 0; y < 8; y++) {
			int32_t sums[8] = { 0 };
			for (int v = 0; v < rows; v++) {
				for (int x = 0; x < 8; x++) {
					sums[x] += half[v * 8 + x] * waves[v][y];
				}
			}
			uint8_t* const row = to + (uint32_t) y * p->stride;
			for (int x = 0; x < 8; x++) {
				int32_t const v = ((sums[x] + (1 << 15)) >> 16) + 128;
				row[x] = (uint8_t) (v < 0 ? 0 : v > 255 ? 255 : v);
			}
		}
		return;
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

static int32_t steady(struct Jpeg* j, struct Part* p) {
	p->before += value(j, code(j, &j->codes[0][p->dc]) & 15);
	return p->before = p->before < -32768 ? -32768 : p->before > 32767 ? 32767 : p->before;
}

static void block(struct Jpeg* j, struct Part* p, uint8_t* to) {
	int32_t in[64] = { 0 };
	const uint16_t* const quant = j->quant[p->quant];
	in[0] = steady(j, p) * quant[0];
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
	dots(p, in, rows, to);
}

static void refine(struct Jpeg* j, int16_t* v) {
	if (bit(j) && !(*v & 1 << j->low)) {
		*v = (int16_t) (*v + (*v < 0 ? -(1 << j->low) : 1 << j->low));
	}
}

// A block's part of a scan, when the blocks come in several: all of it, or some of the 64 numbers, or one more bit of them
static void keep(struct Jpeg* j, struct Part* p, int16_t* v) {
	if (!j->first) {
		if (j->high) {
			*v = (int16_t) (*v | bit(j) << j->low);
		} else {
			int32_t const d = steady(j, p) * (1 << j->low);
			*v = (int16_t) (d < -32768 ? -32768 : d > 32767 ? 32767 : d);
		}
	}
	int i = j->first ? j->first : 1;
	if (!j->empty) {
		for (; i <= j->last && !j->over; i++) {
			int const c = code(j, &j->codes[1][p->ac]), size = c & 15;
			int skip = c >> 4;
			if (!size && skip < 15) {
				j->empty = 1 << skip;
				for (int k = skip; k--;) {
					j->empty += bit(j) << k;
				}
				break;
			}
			if (!j->high) {
				i += skip;
				if (size && i <= j->last) {
					int32_t const d = value(j, size) * (1 << j->low);
					v[zigzag[i]] = (int16_t) (d < -32768 ? -32768 : d > 32767 ? 32767 : d);
				}
				continue;
			}
			int const fresh = !size ? 0 : bit(j) ? 1 << j->low : -(1 << j->low);
			for (; i <= j->last; i++) {
				int16_t* const at = &v[zigzag[i]];
				if (*at) {
					refine(j, at);
				} else if (!skip--) {
					*at = (int16_t) fresh;
					break;
				}
			}
		}
	}
	if (j->empty) {
		for (; j->high && i <= j->last; i++) {
			if (v[zigzag[i]]) {
				refine(j, &v[zigzag[i]]);
			}
		}
		j->empty--;
	}
}

// Everything kept, as dots
static void show(struct Jpeg* j) {
	for (int i = 0; i < j->count; i++) {
		const struct Part* const p = &j->parts[i];
		const int16_t* v = p->waves;
		for (uint32_t y = 0; y < p->rows; y += 8) {
			for (uint32_t x = 0; x < p->stride; x += 8, v += 64) {
				int32_t in[64] = { 0 };
				int rows = 1;
				for (int k = 0; k < 64; k++) {
					int const to = zigzag[k];
					in[to] = v[to] * j->quant[p->quant][k];
					rows = v[to] && to / 8 >= rows ? to / 8 + 1 : rows;
				}
				dots(p, in, rows, p->dots + y * p->stride + x);
			}
		}
	}
}

static void scan(struct Jpeg* j) {
	int left = j->restart, across = j->across, down = j->down;
	bool const alone = j->inCount == 1 && j->count > 1;
	if (alone) {
		// A part on its own has just the blocks its picture needs
		uint32_t const wide = (uint32_t) j->across * 8, high = (uint32_t) j->down * 8;
		uint32_t w = 0, h = 0;
		for (int i = 0; i < j->count; i++) {
			w = j->parts[i].stride > w ? j->parts[i].stride : w;
			h = j->parts[i].rows > h ? j->parts[i].rows : h;
		}
		uint32_t const most = w / wide, tall = h / high;
		across = (int) ((((uint32_t) (j->width * j->in[0]->across) + most - 1) / most + 7) / 8);
		down = (int) ((((uint32_t) (j->height * j->in[0]->down) + tall - 1) / tall + 7) / 8);
	}
	j->have = 0;
	j->over = false;
	j->empty = 0;
	j->parts[0].before = j->parts[1].before = j->parts[2].before = 0;
	for (int y = 0; y < down; y++) {
		for (int x = 0; x < across; x++) {
			if (j->restart && !left--) {
				// To the marker, and past it
				j->have = 0;
				while (j->at + 1 < j->end && !(j->at[0] == 0xFF && j->at[1] >= 0xD0 && j->at[1] <= 0xD7)) {
					j->at++;
				}
				j->at += j->at + 1 < j->end ? 2 : 0;
				j->over = false;
				j->empty = 0;
				j->parts[0].before = j->parts[1].before = j->parts[2].before = 0;
				left = j->restart - 1;
			}
			for (int i = 0; i < j->inCount; i++) {
				struct Part* const p = j->in[i];
				for (int k = 0; k < (alone ? 1 : p->across * p->down) && !j->over; k++) {
					uint32_t const bx = (uint32_t) (alone ? x : x * p->across + k % p->across), by = (uint32_t) (alone ? y : y * p->down + k / p->across);
					if (p->waves) {
						keep(j, p, p->waves + (by * (p->stride / 8) + bx) * 64);
					} else {
						block(j, p, p->dots + by * 8 * p->stride + bx * 8);
					}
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
	int const count = size ? d[0] : 0;
	if (!j->count || count < 1 || count > j->count || size < 1 + 2u * (unsigned) count || j->scans++ >= MOST_SCANS) {
		return false;
	}
	j->first = j->high = j->low = 0;
	j->last = 63;
	if (j->progressive) {
		if (size < 4 + 2u * (unsigned) count) {
			return false;
		}
		const uint8_t* const e = d + 1 + 2 * count;
		j->first = e[0];
		j->last = e[1];
		j->high = e[2] >> 4;
		j->low = e[2] & 15;
		if (j->first > j->last || j->last > 63 || j->low > 13 || (j->first ? count > 1 : j->last)) {
			return false;
		}
	}
	j->inCount = count;
	for (int i = 0; i < count; i++) {
		struct Part* p = NULL;
		for (int k = 0; k < j->count && !p; k++) {
			p = j->parts[k].id == d[1 + 2 * i] ? &j->parts[k] : NULL;
		}
		if (!p) {
			return false;
		}
		p->dc = d[2 + 2 * i] >> 4 & 3;
		p->ac = d[2 + 2 * i] & 3;
		if ((!j->first && !j->high && !j->codes[0][p->dc].there) || (j->last && !j->codes[1][p->ac].there)) {
			return false;
		}
		j->in[i] = p;
	}
	if (j->scans == 1 && (j->progressive || count < j->count)) {
		for (int i = 0; i < j->count; i++) {
			struct Part* const p = &j->parts[i];
			p->waves = calloc((size_t) p->stride * p->rows, sizeof(*p->waves));
			if (!p->waves) {
				return false;
			}
		}
	}
	return true;
}

static uint32_t* colors(const struct Jpeg* j) {
	uint32_t const w = (uint32_t) j->width;
	uint32_t* const out = malloc((size_t) w * (size_t) j->height * sizeof(*out));
	uint8_t* const lines = malloc((size_t) w * 3);
	if (!out || !lines) {
		free(out);
		free(lines);
		return NULL;
	}
	memset(lines, 128, (size_t) w * 3);
	uint32_t wide = 0, high = 0;
	for (int i = 0; i < j->count; i++) {
		wide = j->parts[i].stride > wide ? j->parts[i].stride : wide;
		high = j->parts[i].rows > high ? j->parts[i].rows : high;
	}
	for (uint32_t y = 0; y < (uint32_t) j->height; y++) {
		const uint8_t* v[3] = { lines, lines + w, lines + 2 * w };
		for (int i = 0; i < j->count; i++) {
			const struct Part* const p = &j->parts[i];
			const uint8_t* const from = p->dots + y * p->rows / high * p->stride;
			uint32_t const times = wide / p->stride;   // (each of its dots is this many wide)
			if (times == 1) {
				v[i] = from;
			} else {
				uint8_t* const line = lines + (uint32_t) i * w;
				for (uint32_t x = 0; x < w; x++) {
					line[x] = from[times == 2 ? x >> 1 : x / times];
				}
			}
		}
		uint32_t* const row = out + y * w;
		const uint8_t *const light = v[0], *const blue = v[1], *const red = v[2];
		for (uint32_t x = 0; x < w; x++) {
			int32_t const l = (light[x] << 16) + 32768, b = blue[x] - 128, r = red[x] - 128;
			int32_t const c0 = (l + 91881 * r) >> 16, c1 = (l - 22554 * b - 46802 * r) >> 16, c2 = (l + 116130 * b) >> 16;
			row[x] = 0xFF000000u | (uint32_t) (c0 < 0 ? 0 : c0 > 255 ? 255 : c0) << 16 | (uint32_t) (c1 < 0 ? 0 : c1 > 255 ? 255 : c1) << 8 |
				(uint32_t) (c2 < 0 ? 0 : c2 > 255 ? 255 : c2);
		}
	}
	free(lines);
	return out;
}

uint32_t* phoneJpeg(const uint8_t* data, size_t size, int* width, int* height) {
	if (size < 4 || data[0] != 0xFF || data[1] != 0xD8) {
		return NULL;
	}
	struct Jpeg* const j = calloc(1, sizeof(*j));
	uint32_t* out = NULL;
	bool good = j;
	for (size_t at = 2; good && !out && at + 4 <= size && !(data[at] == 0xFF && data[at + 1] == 0xD9);) {
		if (data[at] != 0xFF || data[at + 1] == 0xFF || data[at + 1] == 0 || (data[at + 1] >= 0xD0 && data[at + 1] <= 0xD7)) {
			at++;
			continue;
		}
		int const kind = data[at + 1];
		size_t const says = (size_t) (data[at + 2] << 8 | data[at + 3]), length = says < 2 ? 0 : says - 2 < size - at - 4 ? says - 2 : size - at - 4;
		const uint8_t* const d = data + at + 4;
		at += 4 + length;
		switch (kind) {
		case 0xC0: case 0xC1: case 0xC2:
			good = frame(j, d, length);
			j->progressive = kind == 0xC2;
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
			if (good || (j->scans > 1 && j->parts[0].waves)) {
				if (!good) {
					// What came before it still shows
					at = size;
					good = true;
					break;
				}
				j->at = data + at;
				j->end = data + size;
				scan(j);
				if (!j->parts[0].waves) {
					out = colors(j);
					good = out;
				}
				at = (size_t) (j->at - data);
			}
			break;
		case 0xC3: case 0xC5: case 0xC6: case 0xC7: case 0xC9: case 0xCA: case 0xCB: case 0xCD: case 0xCE: case 0xCF:
			good = false;
			break;
		default:
			break;
		}
	}
	if (good && !out && j->scans && j->parts[0].waves) {
		show(j);
		out = colors(j);
	}
	if (j) {
		*width = j->width;
		*height = j->height;
		for (int i = 0; i < 3; i++) {
			free(j->parts[i].dots);
			free(j->parts[i].waves);
		}
	}
	free(j);
	return out;
}
