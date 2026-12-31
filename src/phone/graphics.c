/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Drawing, for javax/microedition/lcdui/Graphics and Image. A picture is an int[] of 0xAARRGGBB in the Java heap.
// Everything's in whole numbers, so it's the same on every host, and whatever a game asks for stays inside its
// picture: coordinates are widened before they're added and cut to the clip before they're used.

#ifdef __aarch64__
#include <arm_neon.h>
#endif
#include "phone/phone.h"
#include "vm/internal.h"

#include <stdlib.h>

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

// The time drawing takes, in the machine's units
void payDrawing(struct Vm* vm, int64_t pixels) { vm->s->left -= 16 + (int32_t) (pixels >> 3); }

static int64_t least(int64_t a, int64_t b) { return a < b ? a : b; }
static int64_t most(int64_t a, int64_t b) { return a > b ? a : b; }

bool surfaceOf(const struct Vm* vm, uint32_t g, struct Surface* s) {
	const struct Phone* const p = phoneOf(vm);
	#define FIELD(name) ((int32_t) get32(vm, g + p->graphics.name))
	uint32_t length = 0;
	Ref const pixels = (Ref) FIELD(pixels);
	s->pixels = pixels ? (uint32_t*) (void*) arrayData(vm, pixels, &length) : NULL;
	int64_t const width = FIELD(width), height = FIELD(height);
	if (!s->pixels || width <= 0 || height <= 0 || width * height > length) {
		return false;
	}
	s->width = width;
	s->height = height;
	s->x0 = most(FIELD(x0), 0);
	s->y0 = most(FIELD(y0), 0);
	s->x1 = least(FIELD(x1), width);
	s->y1 = least(FIELD(y1), height);
	s->tx = FIELD(tx);
	s->ty = FIELD(ty);
	s->color = (uint32_t) FIELD(color);
	s->dotted = FIELD(dotted);
	s->drawn = p->drawn && width == p->width && height == p->height ? p->drawn : NULL;
	s->unseen = s->drawn && p->mute && !s->drawn->watched;
	#undef FIELD
	return s->x0 < s->x1 && s->y0 < s->y1;
}

// x / 255 rounded, for x to 255 * 255
static inline uint32_t over255(uint32_t x) { return (x + 128 + ((x + 128) >> 8)) >> 8; }

static inline uint32_t blend(uint32_t d, uint32_t s) {
	uint32_t const a = s >> 24;
	if (a == 255 || !(d >> 24)) {
		return s;
	}
	if (!a) {
		return d;
	}
	uint32_t const rest = 255 - a;
	if (d >> 24 == 255) {
		return 0xFF000000 | over255((s >> 16 & 255) * a + (d >> 16 & 255) * rest) << 16 |
			over255((s >> 8 & 255) * a + (d >> 8 & 255) * rest) << 8 | over255((s & 255) * a + (d & 255) * rest);
	}
	// Onto a picture that's see-through itself
	uint32_t const under = over255((d >> 24) * rest), all = a + under;
	#define PART(shift) (((s >> shift & 255) * a + (d >> shift & 255) * under + all / 2) / all << shift)
	return all << 24 | PART(16) | PART(8) | PART(0);
	#undef PART
}

static void note(struct Drawn* d, int64_t x0, int64_t y0, int64_t x1, int64_t y1) {
	bool const none = d->x0 >= d->x1;
	d->x0 = none || x0 < d->x0 ? (int) x0 : d->x0;
	d->y0 = none || y0 < d->y0 ? (int) y0 : d->y0;
	d->x1 = none || x1 > d->x1 ? (int) x1 : d->x1;
	d->y1 = none || y1 > d->y1 ? (int) y1 : d->y1;
}

void noteView(struct Phone* phone, int64_t x0, int64_t y0, int64_t x1, int64_t y1) {
	if (phone->drawn && x0 < x1 && y0 < y1) {
		note(phone->drawn, x0, y0, x1, y1);
	}
}

static void notePlaced(struct Placed* list, int64_t x, int64_t y, int64_t w, int64_t h) {
	if (w < 96 || h < 64) {
		return;
	}
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		if (!list[i].count || (list[i].x == x && list[i].y == y && list[i].width == w && list[i].height == h)) {
			list[i] = (struct Placed) { (int) x, (int) y, (int) w, (int) h, list[i].count + 1 };
			break;
		}
	}
}

static void shown(struct Drawn* d) {
	for (int i = 0; i < DRAWN_BOXES && d->x0 < d->x1; i++) {
		if (!d->boxes[i].count || (d->boxes[i].x0 == d->x0 && d->boxes[i].y0 == d->y0 && d->boxes[i].x1 == d->x1 && d->boxes[i].y1 == d->y1)) {
			d->boxes[i].x0 = d->x0, d->boxes[i].y0 = d->y0, d->boxes[i].x1 = d->x1, d->boxes[i].y1 = d->y1;
			d->boxes[i].count++;
			break;
		}
	}
	d->x0 = d->x1 = 0;
}

void drawSpan(const struct Surface* s, int64_t from, int64_t to, int64_t y, uint32_t color) {
	from = most(from, s->x0);
	to = least(to, s->x1);
	if (y < s->y0 || y >= s->y1 || from >= to) {
		return;
	}
	if (s->drawn) {
		note(s->drawn, from, y, to, y + 1);
		if (s->unseen) {
			return;
		}
	}
	uint32_t* const row = s->pixels + y * s->width;
	if (color >> 24 == 255) {
		for (int64_t x = from; x < to; x++) {
			row[x] = color;
		}
	} else {
		for (int64_t x = from; x < to; x++) {
			row[x] = blend(row[x], color);
		}
	}
}

static void rectangle(const struct Surface* s, int64_t x, int64_t y, int64_t w, int64_t h) {
	for (int64_t row = most(y, s->y0), end = least(y + h, s->y1); row < end; row++) {
		drawSpan(s, x, x + w, row, s->color);
	}
}

static int64_t clipped(const struct Surface* s, int64_t w, int64_t h) {
	return most(least(w, s->x1 - s->x0), 0) * most(least(h, s->y1 - s->y0), 0);
}

// (this, x, y, w, h)
NATIVE(fillRect) {
	struct Surface s;
	if (args[3] > 0 && args[4] > 0 && surfaceOf(vm, REF(0), &s)) {
		payDrawing(vm, clipped(&s, args[3], args[4]));
		rectangle(&s, args[1] + s.tx, args[2] + s.ty, args[3], args[4]);
		if (s.drawn) {
			notePlaced(s.drawn->fills, args[1] + s.tx, args[2] + s.ty, args[3], args[4]);
		}
	}
	return NATIVE_OK;
}

// n / d to the nearest whole number, halves up
static int64_t nearest(int64_t n, int64_t d) {
	int64_t const twice = 2 * n + d, by = 2 * d;
	return twice >= 0 ? twice / by : -((-twice + by - 1) / by);
}

static void line(const struct Surface* s, int64_t x0, int64_t y0, int64_t x1, int64_t y1) {
	int64_t const dx = x1 - x0, dy = y1 - y0;
	bool const steep = llabs(dy) > llabs(dx);
	int64_t const n = steep ? llabs(dy) : llabs(dx);
	if (!n) {
		drawSpan(s, x0, x0 + 1, y0, s->color);
		return;
	}
	if (!dy && !s->dotted) {
		drawSpan(s, least(x0, x1), most(x0, x1) + 1, y0, s->color);
		return;
	}
	// Only the steps that are inside the clip along the longer way
	int64_t const at = steep ? y0 : x0, way = (steep ? dy : dx) > 0 ? 1 : -1;
	int64_t const low = steep ? s->y0 : s->x0, high = (steep ? s->y1 : s->x1) - 1;
	int64_t const first = most(0, way > 0 ? low - at : at - high), last = least(n, way > 0 ? high - at : at - low);
	for (int64_t i = first; i <= last; i++) {
		if (s->dotted && (i & 2)) {
			continue;
		}
		int64_t const x = steep ? x0 + nearest(dx * i, n) : x0 + way * i;
		int64_t const y = steep ? y0 + way * i : y0 + nearest(dy * i, n);
		drawSpan(s, x, x + 1, y, s->color);
	}
}

// (this, x0, y0, x1, y1)
NATIVE(drawLine) {
	struct Surface s;
	if (surfaceOf(vm, REF(0), &s)) {
		payDrawing(vm, 4 * least(most(llabs((int64_t) args[3] - args[1]), llabs((int64_t) args[4] - args[2])), s.width));
		line(&s, args[1] + s.tx, args[2] + s.ty, args[3] + s.tx, args[4] + s.ty);
	}
	return NATIVE_OK;
}

// (this, x, y, w, h): w + 1 by h + 1 dots
NATIVE(drawRect) {
	struct Surface s;
	int64_t const w = args[3], h = args[4];
	if (w >= 0 && h >= 0 && surfaceOf(vm, REF(0), &s)) {
		int64_t const x = args[1] + s.tx, y = args[2] + s.ty;
		payDrawing(vm, 8 * (least(w, s.width) + least(h, s.y1)));
		line(&s, x, y, x + w, y);
		if (h) {
			line(&s, x, y + h, x + w, y + h);
		}
		if (h > 1) {
			line(&s, x, y + 1, x, y + h - 1);
			if (w) {
				line(&s, x + w, y + 1, x + w, y + h - 1);
			}
		}
	}
	return NATIVE_OK;
}

// --- Round shapes, a row at a time

static uint64_t squareRoot(uint64_t v) {
	uint64_t root = 0;
	if (!v) {
		return 0;
	}
	for (uint64_t bit = 1ull << ((63 - __builtin_clzll(v)) & ~1); bit; bit >>= 2) {
		if (v >= root + bit) {
			v -= root + bit;
			root = (root >> 1) + bit;
		} else {
			root >>= 1;
		}
	}
	return root;
}

// A box with corners an aw by ah ellipse's quarters (its own size for an ellipse): how far row y is in from each side
static int64_t inset(int64_t h, int64_t aw, int64_t ah, int64_t y) {
	int64_t const half2 = ah;   // (in half dots: the rows' middles from the ellipse's)
	int64_t from;
	if (2 * y + 1 < ah) {
		from = ah - (2 * y + 1);
	} else if (2 * (h - y) - 1 < ah) {
		from = ah - (2 * (h - y) - 1);
	} else {
		return 0;
	}
	// The ellipse's half width there, in half dots: aw * sqrt(1 - (from / ah)^2)
	uint64_t const wide = squareRoot((uint64_t) (half2 * half2 - from * from) << 20) * (uint64_t) aw / (uint64_t) ah;
	return (int64_t) (((uint64_t) aw * 1024 - wide + 1024) >> 11);
}

enum { MOST_ROUND = 1 << 14 };

// Fills it, or draws its edge a dot wide
static void round_(const struct Surface* s, int64_t x, int64_t y, int64_t w, int64_t h, int64_t aw, int64_t ah, bool fill) {
	if (w > MOST_ROUND || h > MOST_ROUND || w <= 0 || h <= 0) {
		return;
	}
	aw = most(least(aw, w), 1);
	ah = most(least(ah, h), 1);
	for (int64_t row = most(0, s->y0 - y), end = least(h, s->y1 - y); row < end; row++) {
		int64_t const in = inset(h, aw, ah, row);
		if (fill) {
			drawSpan(s, x + in, x + w - in, y + row, s->color);
			continue;
		}
		if (row == 0 || row == h - 1) {
			drawSpan(s, x + in, x + w - in, y + row, s->color);
			continue;
		}
		// From this row's end to where the next one out begins
		int64_t const beyond = most(inset(h, aw, ah, row - 1), inset(h, aw, ah, row + 1));
		int64_t const to = least(most(beyond, in + 1), (w + 1) / 2);
		drawSpan(s, x + in, x + to, y + row, s->color);
		drawSpan(s, most(x + w - to, x + to), x + w - in, y + row, s->color);
	}
}

// (this, x, y, w, h, aw, ah, fill)
NATIVE(roundRect) {
	struct Surface s;
	bool const fill = args[7];
	int64_t const more = !fill;
	if (args[3] >= 0 && args[4] >= 0 && surfaceOf(vm, REF(0), &s)) {
		payDrawing(vm, clipped(&s, args[3], args[4]));
		round_(&s, args[1] + s.tx, args[2] + s.ty, args[3] + more, args[4] + more, llabs((int64_t) args[5]), llabs((int64_t) args[6]), fill);
	}
	return NATIVE_OK;
}

// (this, x, y, w, h, start, arc, fill). The angles are the box's: 45 degrees is to its corner.
NATIVE(arc) {
	struct Surface s;
	bool const fill = args[7];
	int64_t const w = (int64_t) args[3] + !fill, h = (int64_t) args[4] + !fill;
	int64_t start = args[5], length = args[6];
	if (args[3] < 0 || args[4] < 0 || w > MOST_ROUND || h > MOST_ROUND || !w || !h || !length || !surfaceOf(vm, REF(0), &s)) {
		return NATIVE_OK;
	}
	int64_t const x = args[1] + s.tx, y = args[2] + s.ty;
	payDrawing(vm, 2 * clipped(&s, w, h));
	if (length >= 360 || length <= -360) {
		round_(&s, x, y, w, h, w, h, fill);
		return NATIVE_OK;
	}
	if (length < 0) {
		start += length;
		length = -length;
	}
	start = (start % 360 + 360) % 360;
	double const turn = 3.14159265358979323846 / 180;
	double const ax = mathCos((double) start * turn), ay = mathSin((double) start * turn);
	double const bx = mathCos((double) (start + length) * turn), by = mathSin((double) (start + length) * turn);
	for (int64_t row = most(0, s.y0 - y), end = least(h, s.y1 - y); row < end; row++) {
		int64_t const in = inset(h, w, h, row);
		int64_t const beyond = row == 0 || row == h - 1 ? w : most(most(inset(h, w, h, row - 1), inset(h, w, h, row + 1)), in + 1);
		double const v = (double) (h - 2 * row - 1) / (double) h;
		int64_t const to = least(w - in, s.x1 - x);
		for (int64_t i = most(in, s.x0 - x); i < to;) {
			if (!fill && i >= beyond && i < w - beyond) {
				i = w - beyond;
				continue;
			}
			int64_t stop = !fill && i < beyond ? least(to, beyond) : to;
			bool afterA = false, beforeB = false;
			// Each side of the arc is passed once at the most along a row: where, by halves
			for (int side = 0; side < 2; side++) {
				double const c = side ? bx : ax, d = side ? by : ay;
				#define IN(i) (side ? (double) (2 * (i) + 1 - w) / (double) w * d - v * c >= -1e-9 : c * v - d * ((double) (2 * (i) + 1 - w) / (double) w) >= -1e-9)
				bool const now = IN(i);
				if (IN(stop - 1) != now) {
					int64_t same = i, other = stop - 1;
					while (other - same > 1) {
						int64_t const middle = (same + other) / 2;
						if (IN(middle) == now) {
							same = middle;
						} else {
							other = middle;
						}
					}
					stop = other;
				}
				#undef IN
				*(side ? &beforeB : &afterA) = now;
			}
			if (length <= 180 ? afterA && beforeB : afterA || beforeB) {
				drawSpan(&s, x + i, x + stop, y + row, s.color);
			}
			i = stop;
		}
	}
	return NATIVE_OK;
}

// (this, x0, y0, x1, y1, x2, y2): with its edges
NATIVE(fillTriangle) {
	struct Surface s;
	if (!surfaceOf(vm, REF(0), &s)) {
		return NATIVE_OK;
	}
	int64_t x[3], y[3];
	for (int i = 0; i < 3; i++) {
		x[i] = args[1 + 2 * i] + s.tx;
		y[i] = args[2 + 2 * i] + s.ty;
	}
	int64_t const top = most(least(y[0], least(y[1], y[2])), s.y0), bottom = least(most(y[0], most(y[1], y[2])), s.y1 - 1);
	int64_t drawn = 0;
	for (int64_t row = top; row <= bottom; row++) {
		int64_t left = INT64_MAX, right = INT64_MIN;
		for (int i = 0; i < 3; i++) {
			int const a = y[i] <= y[(i + 1) % 3] ? i : (i + 1) % 3, b = a == i ? (i + 1) % 3 : i;
			if (row < y[a] || row > y[b]) {
				continue;
			}
			if (y[a] == y[b]) {
				left = least(left, least(x[a], x[b]));
				right = most(right, most(x[a], x[b]));
				continue;
			}
			// (Edges are to 2^32 long each way, and their product fits)
			int64_t const at = x[a] + nearest((x[b] - x[a]) / 2 * (row - y[a]), (y[b] - y[a] + 1) / 2 ? (y[b] - y[a] + 1) / 2 : 1);
			int64_t const exact = llabs(x[b] - x[a]) < 1 << 30 ? x[a] + nearest((x[b] - x[a]) * (row - y[a]), y[b] - y[a]) : at;
			left = least(left, exact);
			right = most(right, exact);
		}
		if (left <= right) {
			drawSpan(&s, left, right + 1, row, s.color);
			drawn += most(least(right, s.x1) - most(left, s.x0), 0);
		}
	}
	payDrawing(vm, drawn);
	return NATIVE_OK;
}

// --- Pictures

// Where a picture's part goes when it's turned: the source's dot for the first one drawn, and the steps to the
// next to the right and the next row, in the source's x and y. By Sprite's TRANS_ numbers.
static const struct Turn { int8_t u0, v0, ux, vx, uy, vy; } turns[8] = {   // (u0, v0: 1 for its far side)
	[0] = { 0, 0, 1, 0, 0, 1 }, [1] = { 0, 1, 1, 0, 0, -1 }, [2] = { 1, 0, -1, 0, 0, 1 }, [3] = { 1, 1, -1, 0, 0, -1 },
	[4] = { 0, 0, 0, 1, 1, 0 }, [5] = { 0, 1, 0, -1, 1, 0 }, [6] = { 1, 0, 0, 1, -1, 0 }, [7] = { 1, 1, 0, -1, -1, 0 },
};

// Two dots at a time, or four where there's NEON: most pictures' are there or not, in runs, and few are blended
static inline void blitRow(uint32_t* to, const uint32_t* row, int64_t across, int64_t count) {
	uint64_t const there = 0xFF000000FF000000u;
	int64_t i = 0;
#ifdef __aarch64__
	for (; across == 1 && i + 4 <= count; i += 4) {
		uint32x4_t const c = vld1q_u32(row + i), a = vshrq_n_u32(c, 24);
		uint32x4_t const none = vceqzq_u32(a), all = vceqq_u32(a, vdupq_n_u32(255));
		if (vminvq_u32(vorrq_u32(none, all))) {
			vst1q_u32(to + i, vbslq_u32(all, c, vld1q_u32(to + i)));
			continue;
		}
		for (int k = 0; k < 4; k++) {
			if (row[i + k] >> 24) {
				to[i + k] = blend(to[i + k], row[i + k]);
			}
		}
	}
#endif
	for (; i + 2 <= count; i += 2) {
		uint64_t c;
		if (across == 1) {
			memcpy(&c, row + i, sizeof(c));
		} else {
			uint32_t const both[2] = { row[i * across], row[(i + 1) * across] };
			memcpy(&c, both, sizeof(c));
		}
		uint64_t const a = c & there;
		if (a == there) {
			memcpy(to + i, &c, sizeof(c));
		} else if (a) {
			uint32_t both[2];
			memcpy(both, &c, sizeof(c));
			for (int k = 0; k < 2; k++) {
				if (both[k] >> 24) {
					to[i + k] = blend(to[i + k], both[k]);
				}
			}
		}
	}
	for (; i < count; i++) {
		uint32_t const c = row[i * across];
		if (c >> 24) {
			to[i] = blend(to[i], c);
		}
	}
}

// w by h dots of the source from sx, sy (inside it) to x, y
void blit(const struct Surface* s, const uint32_t* from, int64_t stride, int64_t sx, int64_t sy, int64_t w, int64_t h, int turn, int64_t x,
	int64_t y, bool opaque) {
	const struct Turn* const t = &turns[turn & 7];
	int64_t const dw = turn & 4 ? h : w, dh = turn & 4 ? w : h;
	int64_t const across = t->ux + t->vx * stride, down = t->uy + t->vy * stride;
	int64_t const i0 = most(0, s->x0 - x), i1 = least(dw, s->x1 - x), j0 = most(0, s->y0 - y), j1 = least(dh, s->y1 - y);
	const uint32_t* const whole = from;
	from += (sy + (t->v0 ? h - 1 : 0)) * stride + sx + (t->u0 ? w - 1 : 0);
	if (s->drawn && j0 < j1 && i0 < i1) {
		note(s->drawn, x + i0, y + j0, x + i1, y + j1);
		notePlaced(s->drawn->pictures, x, y, dw, dh);
		*(turn & 4 ? &s->drawn->onSide : &s->drawn->upright) += 1;
		if (s->unseen) {
			return;
		}
	}
	for (int64_t j = j0; j < j1 && i0 < i1; j++) {
		uint32_t* const to = s->pixels + (y + j) * s->width + x;
		const uint32_t* const row = from + j * down;
		if (opaque && across == 1) {
			if (i1 - i0 < 16 && s->pixels != whole) {   // (a call takes longer than so few dots)
				for (int64_t i = i0; i < i1; i++) {
					to[i] = row[i];
				}
				continue;
			}
			memmove(to + i0, row + i0, (size_t) (i1 - i0) * sizeof(*to));
			continue;
		}
		if (across == 1 && (to + i1 <= row + i0 || row + i1 <= to + i0)) {
			blitRow(to + i0, row + i0, 1, i1 - i0);
		} else if (across != 1 && s->pixels != whole) {
			blitRow(to + i0, row + i0 * across, across, i1 - i0);
		} else {
			// (A picture onto itself, dot by dot)
			for (int64_t i = i0; i < i1; i++) {
				uint32_t const c = row[i * across];
				if (c >> 24) {
					to[i] = blend(to[i], c);
				}
			}
		}
	}
}

// (this, pixels, width, height, alpha, sx, sy, w, h, turn, x, y): the part is inside the picture, as Java has checked
NATIVE(drawPixels) {
	struct Surface s;
	NOT_NULL(args[1]);
	uint32_t length = 0;
	const uint32_t* const from = (const uint32_t*) (const void*) arrayData(vm, REF(1), &length);
	int64_t const width = args[2], height = args[3], sx = args[5], sy = args[6], w = args[7], h = args[8];
	if (width > 0 && height > 0 && width * height <= length && sx >= 0 && sy >= 0 && w > 0 && h > 0 && sx + w <= width && sy + h <= height &&
		surfaceOf(vm, REF(0), &s)) {
		payDrawing(vm, args[9] & 4 ? clipped(&s, h, w) : clipped(&s, w, h));
		blit(&s, from, width, sx, sy, w, h, args[9], args[10] + s.tx, args[11] + s.ty, !args[4]);
	}
	return NATIVE_OK;
}

// (this, rgb, offset, scan, x, y, w, h, alpha)
NATIVE(drawRgb) {
	struct Surface s;
	NOT_NULL(args[1]);
	uint32_t length = 0;
	const uint32_t* const from = (const uint32_t*) (const void*) arrayData(vm, REF(1), &length);
	int64_t const offset = args[2], scan = args[3], w = args[6], h = args[7];
	bool const alpha = args[8];
	if (w <= 0 || h <= 0) {
		return NATIVE_OK;
	}
	int64_t const last = offset + scan * (h - 1);
	if (offset < 0 || least(offset, last) < 0 || most(offset, last) + w > length) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	if (surfaceOf(vm, REF(0), &s)) {
		int64_t const x = args[4] + s.tx, y = args[5] + s.ty;
		payDrawing(vm, clipped(&s, w, h));
		int64_t const i0 = most(0, s.x0 - x), i1 = least(w, s.x1 - x);
		if (s.drawn && i0 < i1 && y < s.y1 && y + h > s.y0) {
			note(s.drawn, x + i0, most(y, s.y0), x + i1, least(y + h, s.y1));
			notePlaced(s.drawn->pictures, x, y, w, h);
		}
		for (int64_t j = most(0, s.y0 - y), end = least(h, s.y1 - y); j < end && i0 < i1 && !s.unseen; j++) {
			uint32_t* const to = s.pixels + (y + j) * s.width + x;
			const uint32_t* const row = from + offset + j * scan;
			for (int64_t i = i0; i < i1; i++) {
				to[i] = alpha ? blend(to[i], row[i]) : row[i] | 0xFF000000;
			}
		}
	}
	return NATIVE_OK;
}

// (this, sx, sy, w, h, x, y), all but the size on the picture itself
NATIVE(copyArea) {
	struct Surface s;
	int64_t const sx = args[1], sy = args[2], w = args[3], h = args[4], x = args[5], y = args[6];
	if (w > 0 && h > 0 && surfaceOf(vm, REF(0), &s)) {
		if (sx < 0 || sy < 0 || sx + w > s.width || sy + h > s.height) {
			return throwNew(vm, "java/lang/IllegalArgumentException", NULL);
		}
		payDrawing(vm, clipped(&s, w, h));
		int64_t const i0 = most(0, s.x0 - x), i1 = least(w, s.x1 - x), j0 = most(0, s.y0 - y), j1 = least(h, s.y1 - y);
		for (int64_t n = 0; n < j1 - j0 && i0 < i1; n++) {
			int64_t const j = y > sy ? j1 - 1 - n : j0 + n;   // (the rows it hasn't written over yet)
			memmove(s.pixels + (y + j) * s.width + x + i0, s.pixels + (sy + j) * s.width + sx + i0, (size_t) (i1 - i0) * sizeof(*s.pixels));
		}
	}
	return NATIVE_OK;
}

// --- Text

// Whether it's in there, in small letters or big ones
static bool says(const uint16_t* text, uint32_t count, const char* word) {
	uint32_t const length = (uint32_t) strlen(word);
	for (uint32_t i = 0; i + length <= count; i++) {
		uint32_t k = 0;
		while (k < length && (text[i + k] | 0x20) == (uint8_t) word[k]) {
			k++;
		}
		if (k == length) {
			return true;
		}
	}
	return false;
}

// (this, text, from, count, x, y, font): x and y are the first letter's left end and the top of the line
NATIVE(drawText) {
	struct Surface s;
	NOT_NULL(args[1]);
	uint32_t length = 0;
	const uint16_t* text = stringChars(vm, REF(1), &length);
	uint32_t from = (uint32_t) args[2], count = (uint32_t) args[3];
	if (from > length || count > length - from || !surfaceOf(vm, REF(0), &s)) {
		return NATIVE_OK;
	}
	if (phoneOf(vm)->drawn) {
		phoneOf(vm)->drawn->upright++;
		phoneOf(vm)->drawn->turn |= says(text + from, count, "rotate") || says(text + from, count, "landscape") || says(text + from, count, "turn your") ||
			says(text + from, count, "screen mode") || says(text + from, count, "switch to other");
	}
	struct Fonts* const fonts = phoneOf(vm)->fonts;
	int const font = args[6];
	uint16_t* const drawn = scriptText(text + from, &count);
	if (drawn) {
		text = drawn;
		from = 0;
	}
	int64_t x = args[4] + s.tx, last = x;
	int64_t const y = args[5] + s.ty, base = y + fontBaseline(fonts, font), start = x;
	for (uint32_t i = 0; i < count && x < s.x1 + 64; i++) {
		const struct Glyph* const g = fontGlyph(fonts, font, text[from + i]);
		int64_t const gx = g->over ? (last + x - g->w) / 2 : x + g->x, gy = base + g->y;
		for (int64_t j = most(0, s.y0 - gy), end = least(g->h, s.y1 - gy); j < end && !s.unseen; j++) {
			uint32_t* const to = s.pixels + (gy + j) * s.width + gx;
			const uint8_t* const row = g->alpha + j * g->w;
			for (int64_t k = most(0, s.x0 - gx), stop = least(g->w, s.x1 - gx); k < stop; k++) {
				if (row[k]) {
					to[k] = blend(to[k], over255(row[k] * (s.color >> 24)) << 24 | (s.color & 0xFFFFFF));
				}
			}
		}
		payDrawing(vm, 4 * g->w * g->h);
		last = g->over ? last : x;
		x += g->advance;
	}
	free(drawn);
	if (font & 4) {
		rectangle(&s, start, base + 1, x - start, 1);
	}
	return NATIVE_OK;
}

NATIVE(textWidth) {   // (text, from, count, font)
	NOT_NULL(args[0]);
	uint32_t length = 0;
	const uint16_t* const text = stringChars(vm, REF(0), &length);
	uint32_t const from = (uint32_t) args[1], count = (uint32_t) args[2];
	int32_t width = 0;
	if (from <= length && count <= length - from) {
		uint32_t drawn = count;
		uint16_t* const shaped = scriptText(text + from, &drawn);
		for (uint32_t i = 0; i < drawn; i++) {
			width += fontGlyph(phoneOf(vm)->fonts, args[3], shaped ? shaped[i] : text[from + i])->advance;
		}
		free(shaped);
	}
	vm->s->left -= (int32_t) least(count, 1 << 20) * 2;
	args[0] = width;
	return NATIVE_OK;
}
NATIVE(fontCharWidth) { args[0] = fontGlyph(phoneOf(vm)->fonts, args[1], (uint16_t) args[0])->advance; return NATIVE_OK; }
NATIVE(fontHeightOf) { args[0] = fontHeight(phoneOf(vm)->fonts, args[0]); return NATIVE_OK; }
NATIVE(fontBaselineOf) { args[0] = fontBaseline(phoneOf(vm)->fonts, args[0]); return NATIVE_OK; }

// --- Files

// (bytes, from, count, about): the pixels, with the width, the height and whether any's see-through in about; null
// when it isn't a picture this reads
NATIVE(decode) {
	NOT_NULL(args[0]);
	NOT_NULL(args[3]);
	uint32_t length = 0, room = 0;
	const uint8_t* const data = arrayData(vm, REF(0), &length);
	uint32_t const from = (uint32_t) args[1], count = (uint32_t) args[2];
	int32_t* const about = (int32_t*) (void*) arrayData(vm, REF(3), &room);
	int width = 0, height = 0;
	bool alpha = false;
	uint32_t* pixels = NULL;
	if (from <= length && count <= length - from && room >= 3) {
		pixels = phonePng(data + from, count, &width, &height, &alpha);
		pixels = pixels ? pixels : phoneJpeg(data + from, count, &width, &height);
		pixels = pixels ? pixels : phoneGif(data + from, count, &width, &height, &alpha);
		pixels = pixels ? pixels : phoneBmp(data + from, count, &width, &height);
	}
	args[0] = 0;
	if (!pixels) {
		return NATIVE_OK;
	}
	about[0] = width;
	about[1] = height;
	about[2] = alpha;
	Ref const made = newArray(vm, TYPE(T_INT, 1), width * height);
	if (made) {
		memcpy(arrayData(vm, made, &length), pixels, (size_t) width * (size_t) height * sizeof(*pixels));
		payDrawing(vm, 16ll * width * height);
	}
	free(pixels);
	args[0] = (int32_t) made;
	return made ? NATIVE_OK : NATIVE_THROW;
}

// (pixels, width, height, sx, sy, w, h, x, y): part of a picture to the phone's screen
NATIVE(flush) {
	NOT_NULL(args[0]);
	uint32_t length = 0;
	const uint32_t* const from = (const uint32_t*) (const void*) arrayData(vm, REF(0), &length);
	struct PhoneState* const p = phoneOf(vm)->state;
	int64_t const width = args[1], height = args[2];
	int64_t sx = args[3], sy = args[4], w = args[5], h = args[6], x = args[7], y = args[8];
	if (width <= 0 || height <= 0 || width * height > length) {
		return NATIVE_OK;
	}
	int64_t const left = most(most(-sx, -x), 0), top = most(most(-sy, -y), 0);
	w = least(least(w, width - sx), p->width - x) - left;
	h = least(least(h, height - sy), p->height - y) - top;
	sx += left, x += left, sy += top, y += top;
	// (A game that's only tried out for what it draws has nobody looking at its screen)
	bool const unseen = phoneOf(vm)->drawn && phoneOf(vm)->mute && !phoneOf(vm)->drawn->watched;
	for (int64_t j = 0; j < h && w > 0 && !unseen; j++) {
		memcpy(p->screen + (y + j) * p->width + x, from + (sy + j) * width + sx, (size_t) w * sizeof(*from));
	}
	payDrawing(vm, most(w, 0) * most(h, 0));
	if (phoneOf(vm)->drawn) {
		shown(phoneOf(vm)->drawn);
	}
	return NATIVE_OK;
}

NATIVE(keepScreen) {
	NOT_NULL(args[0]);
	uint32_t length = 0;
	uint32_t* const to = (uint32_t*) (void*) arrayData(vm, REF(0), &length);
	const struct PhoneState* const p = phoneOf(vm)->state;
	int64_t const x = most(args[1], 0), y = most(args[2], 0);
	int64_t const w = least((int64_t) args[1] + args[3], p->width) - x, h = least((int64_t) args[2] + args[4], p->height) - y;
	bool const unseen = phoneOf(vm)->drawn && phoneOf(vm)->mute && !phoneOf(vm)->drawn->watched;   // (nothing was flushed)
	if (w > 0 && h > 0 && !unseen && (int64_t) p->width * p->height <= length) {
		for (int64_t j = 0; j < h; j++) {
			memcpy(to + (y + j) * p->width + x, p->screen + (y + j) * p->width + x, (size_t) w * sizeof(*to));
		}
	}
	return NATIVE_OK;
}

#define GRAPHICS "javax/microedition/lcdui/Graphics."
const struct NativeName graphicsNatives[] = {
	{ GRAPHICS "fill(IIII)V", fillRect },
	{ GRAPHICS "drawLine(IIII)V", drawLine },
	{ GRAPHICS "drawRect(IIII)V", drawRect },
	{ GRAPHICS "roundRect(IIIIIIZ)V", roundRect },
	{ GRAPHICS "arc(IIIIIIZ)V", arc },
	{ GRAPHICS "fillTriangle(IIIIII)V", fillTriangle },
	{ GRAPHICS "drawPixels([IIIZIIIIIII)V", drawPixels },
	{ GRAPHICS "drawRgb([IIIIIIIZ)V", drawRgb },
	{ GRAPHICS "copy(IIIIII)V", copyArea },
	{ GRAPHICS "drawText(Ljava/lang/String;IIIII)V", drawText },
	{ "javax/microedition/lcdui/Font.width(Ljava/lang/String;III)I", textWidth },
	{ "javax/microedition/lcdui/Font.charWidth(CI)I", fontCharWidth },
	{ "javax/microedition/lcdui/Font.height(I)I", fontHeightOf },
	{ "javax/microedition/lcdui/Font.baseline(I)I", fontBaselineOf },
	{ "javax/microedition/lcdui/Image.decode([BII[I)[I", decode },
	{ "arq/Phone.flush([IIIIIIIII)V", flush },
	{ "arq/Phone.keep([IIIII)V", keepScreen },
	{ NULL, NULL },
};
