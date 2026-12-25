/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// For Nokia's DirectGraphics (src/lib's arq/Nokia): pixels in the arrays' own formats, and polygons.

#include "phone/phone.h"
#include "vm/internal.h"

#include <stdlib.h>

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

// (DirectGraphics's TYPE_ numbers)
enum { GRAY_1_VERTICAL = -1, GRAY_1 = 1, GRAY_2 = 2, GRAY_4 = 4, GRAY_8 = 8, RGB_332 = 332, RGB_444 = 444, RGB_555 = 555, RGB_565 = 565, RGB_888 = 888,
	ARGB_1555 = 1555, ARGB_4444 = 4444, ARGB_8888 = 8888 };
enum { MOST_PIXELS = 1 << 24 };

struct Pixels { uint8_t* data; int64_t count; int64_t offset, scan; int format; };   // count, offset and scan in pixels

static int64_t pixelsIn(int format, uint32_t length) {
	return format == GRAY_1 || format == GRAY_1_VERTICAL ? 8 * (int64_t) length : format == GRAY_2 ? 4 * (int64_t) length : format == GRAY_4 ? 2 * (int64_t) length : length;
}

// Whether every pixel of w by h is in it
static bool inside(const struct Pixels* p, int64_t w, int64_t h) {
	int64_t const last = p->offset + p->scan * (h - 1), low = p->offset < last ? p->offset : last, high = (p->offset > last ? p->offset : last) + w;
	if (p->format == GRAY_1_VERTICAL) {
		// Rows of bytes, eight dots high
		return p->offset >= 0 && p->scan >= w && ((p->offset / p->scan + h - 1) / 8 + 1) * p->scan <= p->count / 8 + p->scan - (p->offset % p->scan + w);
	}
	return low >= 0 && high <= p->count;
}

// Where a gray pixel of few bits is
static uint8_t* grayAt(const struct Pixels* p, int64_t x, int64_t y, int* shift) {
	if (p->format == GRAY_1_VERTICAL) {
		int64_t const row = p->offset / p->scan + y;
		*shift = (int) (row & 7);
		return p->data + (row >> 3) * p->scan + p->offset % p->scan + x;
	}
	int64_t const at = (p->offset + y * p->scan + x) * p->format;
	*shift = 8 - p->format - (int) (at & 7);
	return p->data + (at >> 3);
}

static uint32_t gray(const struct Pixels* p, int64_t x, int64_t y) {   // 0 to 255
	int shift = 0;
	int const width = p->format < 0 ? 1 : p->format;
	unsigned const most = (1u << width) - 1;
	return (*grayAt(p, x, y, &shift) >> shift & most) * 255 / most;
}

static uint32_t from5(uint32_t v) { return (v & 31) << 3 | (v & 31) >> 2; }

static uint32_t getPixel(const struct Pixels* p, int64_t x, int64_t y) {
	int64_t const at = p->offset + y * p->scan + x;
	uint16_t s = 0;
	if (p->format >= RGB_444 && p->format != RGB_888 && p->format != ARGB_8888) {
		memcpy(&s, p->data + at * 2, 2);
	}
	switch (p->format) {
	case GRAY_1: case GRAY_1_VERTICAL: return gray(p, x, y) ? 0xFF000000 : 0xFFFFFFFF;   // (on is dark)
	case GRAY_2: case GRAY_4: case GRAY_8: return 0xFF000000 | gray(p, x, y) * 0x010101;
	case RGB_332: {
		uint32_t const v = p->data[at], r = v >> 5, g = v >> 2 & 7, b = v & 3;
		return 0xFF000000 | (r * 255 / 7) << 16 | (g * 255 / 7) << 8 | b * 85;
	}
	case RGB_444: return 0xFF000000 | (s >> 8 & 15) * 17u << 16 | (s >> 4 & 15) * 17u << 8 | (s & 15) * 17u;
	case ARGB_4444: return (s >> 12) * 17u << 24 | (s >> 8 & 15) * 17u << 16 | (s >> 4 & 15) * 17u << 8 | (s & 15) * 17u;
	case RGB_555: return 0xFF000000 | from5(s >> 10) << 16 | from5(s >> 5) << 8 | from5(s);
	case ARGB_1555: return (s & 0x8000 ? 0xFF000000 : 0) | from5(s >> 10) << 16 | from5(s >> 5) << 8 | from5(s);
	case RGB_565: return 0xFF000000 | from5(s >> 11) << 16 | ((s >> 5 & 63u) << 2 | (s >> 9 & 3u)) << 8 | from5(s);
	default: {
		uint32_t v;
		memcpy(&v, p->data + at * 4, 4);
		return p->format == RGB_888 ? v | 0xFF000000 : v;
	}
	}
}

static void putGray(const struct Pixels* p, int64_t x, int64_t y, unsigned value) {   // value 0 to 255
	int shift = 0;
	int const width = p->format < 0 ? 1 : p->format;
	unsigned const most = (1u << width) - 1;
	uint8_t* const at = grayAt(p, x, y, &shift);
	*at = (uint8_t) ((*at & ~(most << shift)) | (value >> (8 - width)) << shift);
}

static void putPixel(const struct Pixels* p, int64_t x, int64_t y, uint32_t c) {
	int64_t const at = p->offset + y * p->scan + x;
	uint32_t const a = c >> 24, r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, light = (r * 77 + g * 151 + b * 28) >> 8;
	uint32_t s = 0;
	switch (p->format) {
	case GRAY_1: case GRAY_1_VERTICAL: putGray(p, x, y, 255 - light); return;
	case GRAY_2: case GRAY_4: case GRAY_8: putGray(p, x, y, light); return;
	case RGB_332: p->data[at] = (uint8_t) ((r & 0xE0) | (g & 0xE0) >> 3 | b >> 6); return;
	case RGB_444: s = (r >> 4) << 8 | (g & 0xF0) | b >> 4; break;
	case ARGB_4444: s = (a >> 4) << 12 | (r >> 4) << 8 | (g & 0xF0) | b >> 4; break;
	case RGB_555: s = (r >> 3) << 10 | (g >> 3) << 5 | b >> 3; break;
	case ARGB_1555: s = (a >= 128 ? 0x8000u : 0) | (r >> 3) << 10 | (g >> 3) << 5 | b >> 3; break;
	case RGB_565: s = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3; break;
	default:
		c = p->format == RGB_888 ? c & 0xFFFFFF : c;
		memcpy(p->data + at * 4, &c, 4);
		return;
	}
	uint16_t const v = (uint16_t) s;
	memcpy(p->data + at * 2, &v, 2);
}

static bool open_(struct Vm* vm, Ref array, int format, int32_t offset, int32_t scan, int64_t w, int64_t h, struct Pixels* p) {
	uint32_t length = 0;
	*p = (struct Pixels) { .data = arrayData(vm, array, &length), .offset = offset, .scan = scan, .format = format };
	p->count = pixelsIn(format, length);
	return inside(p, w, h);
}

// (graphics, pixels, mask, transparency, offset, scan, x, y, w, h, turn, format). Java has checked that the array's
// of the format's type.
NATIVE(draw) {
	NOT_NULL(args[0]);
	NOT_NULL(args[1]);
	int64_t const w = args[8], h = args[9];
	int const format = args[11];
	struct Pixels p, mask;
	if (w <= 0 || h <= 0) {
		return NATIVE_OK;
	}
	if (w * h > MOST_PIXELS || !open_(vm, REF(1), format, args[4], args[5], w, h, &p) ||
		(args[2] && !open_(vm, REF(2), format, args[4], args[5], w, h, &mask))) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	struct Surface s;
	uint32_t* const made = surfaceOf(vm, REF(0), &s) ? malloc((size_t) (w * h) * sizeof(*made)) : NULL;
	if (made) {
		bool const solid = !args[3] && !args[2];
		for (int64_t y = 0; y < h; y++) {
			uint32_t* const row = made + y * w;
			for (int64_t x = 0; x < w; x++) {
				uint32_t const c = getPixel(&p, x, y);
				row[x] = solid ? c | 0xFF000000 : args[2] ? (c & 0xFFFFFF) | gray(&mask, x, y) << 24 : c;
			}
		}
		payDrawing(vm, 2 * w * h);
		blit(&s, made, w, 0, 0, w, h, args[10], args[6] + s.tx, args[7] + s.ty, solid);
		free(made);
	}
	return NATIVE_OK;
}

// (graphics, pixels, mask, offset, scan, x, y, w, h, format)
NATIVE(get) {
	NOT_NULL(args[0]);
	NOT_NULL(args[1]);
	int64_t const w = args[7], h = args[8];
	struct Pixels p, mask;
	if (w <= 0 || h <= 0) {
		return NATIVE_OK;
	}
	if (w * h > MOST_PIXELS || !open_(vm, REF(1), args[9], args[3], args[4], w, h, &p) || (args[2] && !open_(vm, REF(2), args[9], args[3], args[4], w, h, &mask))) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	struct Surface s;
	surfaceOf(vm, REF(0), &s);
	for (int64_t y = 0; s.pixels && y < h; y++) {
		int64_t const fromY = args[6] + s.ty + y;
		for (int64_t x = 0; x < w; x++) {
			int64_t const fromX = args[5] + s.tx + x;
			if (fromX >= 0 && fromY >= 0 && fromX < s.width && fromY < s.height) {
				uint32_t const c = s.pixels[fromY * s.width + fromX];
				putPixel(&p, x, y, c);
				if (args[2]) {
					putGray(&mask, x, y, c >> 24);
				}
			}
		}
	}
	payDrawing(vm, 2 * w * h);
	return NATIVE_OK;
}

// (graphics, xs, from, ys, from, count): filled, in the graphics' color, where a line across has crossed its
// edges an odd number of times
NATIVE(fill) {
	enum { MOST = 256 };
	NOT_NULL(args[0]);
	NOT_NULL(args[1]);
	NOT_NULL(args[3]);
	uint32_t xCount = 0, yCount = 0;
	const int32_t* const xs = (const int32_t*) (const void*) arrayData(vm, REF(1), &xCount);
	const int32_t* const ys = (const int32_t*) (const void*) arrayData(vm, REF(3), &yCount);
	int64_t const from = args[2], fromY = args[4], count = args[5];
	if (from < 0 || fromY < 0 || count < 0 || from + count > xCount || fromY + count > yCount) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	struct Surface s;
	if (count < 3 || !surfaceOf(vm, REF(0), &s)) {
		return NATIVE_OK;
	}
	int64_t drawn = 0;
	for (int64_t row = s.y0; row < s.y1; row++) {
		int64_t at[MOST];
		int n = 0;
		for (int64_t i = 0; i < count && n < MOST; i++) {
			int64_t const k = (i + 1) % count;
			int64_t x0 = xs[from + i] + s.tx, y0 = ys[fromY + i] + s.ty, x1 = xs[from + k] + s.tx, y1 = ys[fromY + k] + s.ty;
			if (y0 > y1) {
				int64_t const x = x0, y = y0;
				x0 = x1, y0 = y1, x1 = x, y1 = y;
			}
			// (By the middle of the row, between the middles of its ends' dots; edges this long are nobody's)
			if (row >= y0 && row < y1 && x1 - x0 < 1 << 30 && x0 - x1 < 1 << 30) {
				int64_t const x = x0 + (x1 - x0) * (2 * (row - y0) + 1) / (2 * (y1 - y0));
				int j = n++;
				for (; j > 0 && at[j - 1] > x; j--) {
					at[j] = at[j - 1];
				}
				at[j] = x;
			}
		}
		for (int i = 0; i + 1 < n; i += 2) {
			drawSpan(&s, at[i], at[i + 1] + 1, row, s.color);
			drawn += at[i + 1] < s.width && at[i] > 0 ? at[i + 1] - at[i] : 0;
		}
	}
	payDrawing(vm, drawn + count * (s.y1 - s.y0) / 4);
	return NATIVE_OK;
}

#define GRAPHICS "Ljavax/microedition/lcdui/Graphics;"
const struct NativeName nokiaNatives[] = {
	{ "arq/Nokia.draw(" GRAPHICS "Ljava/lang/Object;[BZIIIIIIII)V", draw },
	{ "arq/Nokia.get(" GRAPHICS "Ljava/lang/Object;[BIIIIIII)V", get },
	{ "arq/Nokia.fill(" GRAPHICS "[II[III)V", fill },
	{ NULL, NULL },
};
