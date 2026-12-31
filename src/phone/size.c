/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Which screen a game was made for. Its files don't say, so it's tried for a while on a screen bigger than any phone
// had: a game made for one size draws just that much of it, in the corner or the middle, however big the screen is.
// One that fits itself to the screen draws all of it, and gets the size its pictures are for, or a common one.
// All of it goes by the game alone, so it's the same size on every machine.

#include "phone/phone.h"

#include "miniz.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum { WIDE = 480, HIGH = 640, FRAMES = 600, MORE_FRAMES = 1200, LEAST_FRAMES = 240, STILL_FRAMES = 360, BUDGET = 400000 };

static const struct { int16_t width, height; } sizes[] = {
	{ 96, 65 }, { 101, 64 }, { 101, 80 }, { 120, 130 }, { 120, 146 }, { 120, 160 }, { 128, 116 }, { 128, 128 }, { 128, 149 }, { 128, 160 },
	{ 130, 130 }, { 132, 176 }, { 160, 128 }, { 176, 144 }, { 176, 182 }, { 176, 204 }, { 176, 205 }, { 176, 206 }, { 176, 208 }, { 176, 220 },
	{ 208, 208 }, { 220, 176 }, { 240, 240 }, { 240, 298 }, { 240, 299 }, { 240, 300 }, { 240, 304 }, { 240, 320 }, { 240, 400 }, { 240, 432 },
	{ 320, 240 }, { 352, 416 }, { 360, 640 }, { 640, 360 },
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

// The commonest height of the screens that are this wide
static int usual(int width) {
	return width == 128 ? 160 : width == 176 ? 208 : width == 240 ? 320 : 0;
}

static int sizeOf(int width, int height) {
	for (int k = 0; k < SIZES; k++) {
		if (sizes[k].width == width && sizes[k].height == height) {
			return k;
		}
	}
	return -1;
}

// The size with the most votes, the smaller of two; -1 when most are for a screen of any size, or there are none.
// middle: whether they're mostly for something in the middle, which can be a title smaller than the game's screen
static int elected(const struct Drawn* d, bool fits, int* lead, bool* middle) {
	int votes[SIZES + 1] = { 0 }, centred[SIZES + 1] = { 0 };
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
		bool exact = false;
		for (int k = 0; k < SIZES; k++) {
			exact |= w == sizes[k].width && h == sizes[k].height;
		}
		for (int k = 0; k < SIZES; k++) {
			int const sw = sizes[k].width, sh = sizes[k].height;
			int const vote = w == sw && h == sh ? 4 * n : w == sw && h < sh ? (sh - h <= 40 ? 2 * n : n) : w == sw && h - sh <= 3 && !exact ? n : h == sh && h < HIGH && w <= sw && x1 - x0 >= sw / 2 ? n : 0;   // (as high as the trial's own screen says nothing)
			votes[k] += vote + (!x0 && !y0 && w == sw && h == HIGH && sh == usual(sw) ? n : 0);   // (a band just as wide, as high as any screen)
			centred[k] += w < x1 ? vote : 0;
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
	*middle = centred[best] * 2 > votes[best];
	return best < SIZES && votes[best] ? best : -1;
}

// What the trial says so far. Around something in the middle there can be a picture just as big as a phone's screen:
// a frame around a board, or what comes after a small title
static int judged(const struct Drawn* d, int* lead, bool* middle) {
	int const titled = elected(d, false, lead, middle);
	int around = titled;
	for (int i = 0; *middle && i < DRAWN_PICTURES && d->pictures[i].count; i++) {
		int const w = d->pictures[i].width, h = d->pictures[i].height;
		for (int k = 0; k < SIZES && abs(2 * d->pictures[i].x + w - WIDE) <= 2 && abs(2 * d->pictures[i].y + h - HIGH) <= 2; k++) {
			around = w == sizes[k].width && h == sizes[k].height && w >= sizes[around].width && h >= sizes[around].height ? k : around;
		}
	}
	if (around != titled || !fitsWidth(d)) {
		return around;
	}
	bool rest;
	return elected(d, true, lead, &rest);
}

// One in the middle that's drawn from the corner on, too, looks as wide as its right side is far
static int inside(const struct Drawn* d, int best) {
	int whole = 0, middle[SIZES] = { 0 };
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		int const x0 = d->boxes[i].x0, x1 = d->boxes[i].x1, n = d->boxes[i].count;
		whole += !x0 && x1 == sizes[best].width ? n : 0;
		for (int k = 0; k < SIZES; k++) {
			middle[k] += x0 && x1 == sizes[best].width && x0 + x1 == WIDE && x1 - x0 == sizes[k].width && sizes[k].height == usual(sizes[k].width) ? n : 0;
		}
	}
	for (int k = 0; k < SIZES; k++) {
		if (middle[k] > 5 && middle[k] * 3 > whole) {
			return k;
		}
	}
	return best;
}

// A picture drawn over and over from the corner, or as far from it as from the other side, that a smaller size has no room
// for: the size then went by what moves about on it
static int behind(const struct Drawn* d, int best) {
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->pictures[i];
		int const w = p->width + 2 * p->x, h = p->height + 2 * p->y;
		if (p->count > 50 && p->x >= 0 && p->x <= 8 && p->y <= 0 && p->y >= -8 && usual(w) && w > sizes[best].width && h > sizes[best].height && h * 4 > usual(w) * 3 && h <= usual(w)) {
			return sizeOf(w, usual(w));
		}
	}
	return best;
}

static bool exactly(const struct Placed* p, int width, int height) {
	return p->width == width && p->height == height;
}

// A picture as big as a phone's screen in the middle of this one, there most of the time: what's outside it was placed by
// this screen's sides. Or, when nothing's as big as the size found, a box as big as another one filled from the corner on
static int framed(const struct Drawn* d, int best) {
	int const width = sizes[best].width, height = sizes[best].height;
	bool seen = false;
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->pictures[i];
		int const k = p->count > 100 && p->x > 0 && p->y > 0 && 2 * p->x + p->width == WIDE && 2 * p->y + p->height == HIGH ? sizeOf(p->width, p->height) : -1;
		if (k >= 0 && p->width >= 176 && p->height >= 208 && p->width < width && p->height < height) {
			return k;
		}
		seen |= exactly(p, width, height) || exactly(&d->fills[i], width, height);
	}
	for (int i = 0; i < DRAWN_BOXES && !seen; i++) {
		seen = d->boxes[i].count && d->boxes[i].x1 - d->boxes[i].x0 == width && d->boxes[i].y1 - d->boxes[i].y0 == height;
	}
	for (int i = 0; i < DRAWN_PICTURES && !seen; i++) {
		const struct Placed* const p = &d->fills[i];
		if (p->count > 50 && !p->x && !p->y && (exactly(p, 240, 320) || exactly(p, 240, 400))) {
			return sizeOf(p->width, p->height);
		}
	}
	return best;
}

// Nothing's as wide as the size found: it went by the right side of a smaller picture in the middle, and there's one as big
// as the screen of a phone that's just as wide as that
static int centred(const struct Drawn* d, int best) {
	int width = 0, whole = -1;
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->pictures[i];
		if ((p->count && p->width == sizes[best].width) || (d->fills[i].count && d->fills[i].width == sizes[best].width)) {
			return best;
		}
		width = p->count > 5 && p->x > 0 && 2 * p->x + p->width == WIDE && p->x + p->width == sizes[best].width ? p->width : width;
	}
	for (int i = 0; i < DRAWN_PICTURES && width; i++) {
		const struct Placed* const p = &d->pictures[i];
		if (p->count && p->width == width && p->height == usual(width)) {
			return sizeOf(width, usual(width));
		}
		whole = p->count > 5 && exactly(p, 240, 400) && width == 240 ? sizeOf(240, 400) : whole;
	}
	return whole >= 0 ? whole : best;
}

// A game that's as wide as any screen, but never higher than one phone's. Or one with a picture just as big as a phone's
// screen, and a bar above it
static int low(const struct Drawn* d) {
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->pictures[i];
		if (p->count > 5 && !p->x && p->y > 0 && p->height == usual(p->width)) {
			return sizeOf(p->width, p->height);
		}
	}
	int all = 0, most = 0, height = 0;
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		int const n = d->boxes[i].count;
		all += n;
		if (!d->boxes[i].x0 && d->boxes[i].x1 == WIDE && !d->boxes[i].y0 && n > most) {
			most = n;
			height = d->boxes[i].y1;
		}
	}
	if (most < 100 || most * 10 < all * 9) {
		return -1;
	}
	return height == 149 || height == 160 ? sizeOf(128, height) : -1;
}

// A game that paints the left and the right of a screen too big for it, and has its own between the two
static int between(const struct Drawn* d) {
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const left = &d->fills[i];
		for (int k = 0; left->count > 1 && !left->x && k < DRAWN_PICTURES; k++) {
			const struct Placed* const right = &d->fills[k];
			int const width = right->x - left->width;
			if (right->count > 1 && right->y == left->y && right->height == left->height && width > 0 && abs(left->width + right->x - WIDE) <= 2 && right->x + right->width >= WIDE) {
				for (int n = 0; left->height == HIGH && n < DRAWN_PICTURES; n++) {   // (and over it)
					const struct Placed* const top = &d->fills[n];
					int const size = top->count > 1 && !top->x && !top->y && top->width >= WIDE && 2 * top->height < HIGH ? sizeOf(width, HIGH - 2 * top->height) : -1;
					if (size >= 0) {
						return size;
					}
				}
				int const size = left->height == HIGH ? sizeOf(width, usual(width)) : abs(2 * left->y + left->height - HIGH) <= 2 ? sizeOf(width, left->height) : -1;
				if (size >= 0) {
					return size;
				}
			}
		}
	}
	return -1;
}

// A game that draws one part of the screen and never any more, from the corner on, as big as no phone's: the biggest
// of the common screens that has room there
static int within(const struct Drawn* d) {
	static const int common[][2] = { { 240, 320 }, { 176, 208 }, { 128, 160 }, { 128, 128 } };
	int all = 0, most = 0, width = 0, height = 0;
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		all += d->boxes[i].count;
		if (!d->boxes[i].x0 && !d->boxes[i].y0 && d->boxes[i].count > most) {
			most = d->boxes[i].count;
			width = d->boxes[i].x1;
			height = d->boxes[i].y1;
		}
	}
	for (int k = 0; k < 4 && most > 100 && most * 20 > all * 19 && width < WIDE - 10 && height < HIGH - 80; k++) {
		if (common[k][0] <= width && common[k][1] <= height) {
			return width * 4 <= common[k][0] * 5 && height * 4 <= common[k][1] * 5 ? sizeOf(common[k][0], common[k][1]) : -1;
		}
	}
	return -1;
}

// Whether it's one of many that cover the screen side by side: how big those are says nothing about the screen
static bool tiled(const struct Placed* list, const struct Placed* p) {
	int beside = 0;
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		beside += list[i].count && list[i].width == p->width && list[i].height == p->height && list[i].y == p->y &&
			(list[i].x == p->x + p->width || list[i].x == p->x + 2 * p->width);
	}
	return beside == 2 && !p->x;
}

// The size with its top left corner, were it in the middle of the big screen, where the game puts a picture as wide
// as it. Or the one a picture or a filled box is just as big as, in the corner or the middle
static int placed(const struct Drawn* d, bool fits) {
	int best = -1;
	bool once = false;   // all there was of it is a picture that was gone at once
	for (int i = 0; i < 2 * DRAWN_PICTURES; i++) {
		const struct Placed* const p = i < DRAWN_PICTURES ? &d->pictures[i] : &d->fills[i - DRAWN_PICTURES];
		int const x = 2 * p->x + p->width - WIDE, y = 2 * p->y + p->height - HIGH;
		if (tiled(i < DRAWN_PICTURES ? d->pictures : d->fills, p)) {
			continue;
		}
		for (int k = 0; p->count && k < SIZES; k++) {
			int const w = sizes[k].width, h = sizes[k].height;
			bool const above = i < DRAWN_PICTURES && p->width == w && !x && 2 * p->y + h == HIGH && p->height >= h;
			// (A maker's sign can be as big as the smallest phones' screen, so it's the biggest that counts. Not one that's
			// gone at once, or is square as so many pictures are, or a box in the corner when there's more than that sign)
			bool const more = i < DRAWN_PICTURES ? p->count > 1 && (w != h || w <= 128) : (p->count > 5 && abs(x) <= 2 && abs(y) <= 2) || (once && !p->x && !p->y && h == usual(w));
			bool const title = fits && i < DRAWN_PICTURES && p->count > 5 && p->width == w && p->height == h && h == usual(w) && !x && !p->y;
			if ((above || title || (!fits && p->width == w && p->height == h && (!p->x || abs(x) <= 2) && (!p->y || abs(y) <= 2))) &&
					(best < 0 || (more && w > sizes[best].width && h > sizes[best].height))) {
				best = k;
				once = i < DRAWN_PICTURES && p->count == 1;
			}
		}
	}
	if (best >= 0) {
		return best;
	}
	// (Or one drawn over and over in the corner, and short of its last row)
	for (int i = 0; i < DRAWN_PICTURES && !fits; i++) {
		const struct Placed* const p = &d->pictures[i];
		for (int k = 0; p->count > 4 && !p->x && !p->y && k < SIZES; k++) {
			if (p->width == sizes[k].width && p->height == sizes[k].height - 1) {
				return k;
			}
		}
	}
	return -1;
}

// How big the picture in a file is, whatever the file's called: false when it isn't one
// A game that paints all beside its own screen and all below it, to have nothing left there: those say where it ends
static int bordered(const struct Drawn* d, int best) {
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const own = &d->fills[i];
		int const size = sizeOf(own->width, own->height);
		if (own->x || own->y || own->count < 50 || size < 0) {
			continue;
		}
		bool beside = false, below = false;
		for (int k = 0; k < DRAWN_PICTURES; k++) {
			const struct Placed* const p = &d->fills[k];
			if (p->count * 2 > own->count) {
				beside |= p->x == own->width && !p->y;
				below |= !p->x && p->y == own->height;
			}
		}
		if (beside && below) {
			return size;
		}
	}
	return best;
}

// A game that asks for its phone to be turned back upright paints the turned screen all the time, and has shown the
// upright one: how high that is, 0 for a game that doesn't
static int turnedBack(const struct Drawn* d, int width) {
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->fills[i];
		if (p->x || p->y || p->count < 50 || p->height != width || p->width <= width) {
			continue;
		}
		for (int k = 0; k < DRAWN_PICTURES; k++) {
			if ((d->pictures[k].count && exactly(&d->pictures[k], width, p->width)) || (d->fills[k].count && exactly(&d->fills[k], width, p->width))) {
				return p->width;
			}
		}
	}
	return 0;
}

static bool measure(const uint8_t* d, size_t size, int* width, int* height) {
	if (size < 33) {
		return false;
	}
	if (!memcmp(d, "\x89PNG", 4)) {
		*width = d[18] << 8 | d[19];
		*height = d[22] << 8 | d[23];
		return true;
	}
	if (!memcmp(d, "GIF8", 4)) {
		*width = d[6] | d[7] << 8;
		*height = d[8] | d[9] << 8;
		return true;
	}
	if (!memcmp(d, "BM", 2) && !d[15] && !d[16] && !d[17]) {
		bool const old = d[14] == 12;   // (the first kind has them in two bytes each; one from the top down has its height below 0)
		*width = d[18] | d[19] << 8;
		*height = old ? d[20] | d[21] << 8 : abs((int16_t) (d[22] | d[23] << 8));
		return true;
	}
	if (d[0] != 0xFF || d[1] != 0xD8) {
		return false;
	}
	for (size_t at = 2; at + 9 <= size && d[at] == 0xFF; at += 2 + (size_t) (d[at + 2] << 8 | d[at + 3])) {
		int const mark = d[at + 1];
		if (mark >= 0xC0 && mark <= 0xCF && mark != 0xC4 && mark != 0xC8 && mark != 0xCC) {
			*height = d[at + 5] << 8 | d[at + 6];
			*width = d[at + 7] << 8 | d[at + 8];
			return true;
		}
	}
	return false;
}

// The biggest size there's a picture just as wide as, and at least a third as high. Of those as wide, the one that's just
// as high too, or else the nearest; a picture that's much lower doesn't say, so then it's the commonest it
// fits in, as it is for any that isn't just about as high in a game in 3D, or that isn't a PNG: those are banners and
// backgrounds more often, so they have to be half as high as well.
// big: there's one just as wide as the biggest phones', more than a strip
// solid: it's a game in 3D, where pictures with sides that are powers of two are mostly what its models are painted with
// turned: it says it's for a turned phone. Two or more of one of that phone's smaller screens, and none of the bigger one,
// say more than a wide picture of something else. wide: they're of 400x240, which isn't one of the sizes here
static int pictured(const struct Package* package, bool solid, bool turned, bool* big, bool* wide) {
	static const struct { int width, height; } often[] = { { 128, 160 }, { 176, 208 }, { 240, 320 } };
	mz_zip_archive zip = { 0 };
	int best = -1, highest = 0, small = 0, middle = 0, large = 0;
	bool exact = false, loose = solid, more = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return -1;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const d = malloc((size_t) about.m_uncomp_size);
		int w, h;
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, (size_t) about.m_uncomp_size, 0) && measure(d, (size_t) about.m_uncomp_size, &w, &h)) {
			bool const png = d[0] == 0x89;
			small += w == 320 && h == 240;
			middle += w == 400 && h == 240;
			large += w == 640 && h == 360;
			more |= w >= 140 && h >= 130 && ((w & (w - 1)) || (h & (h - 1)));
			*big |= w == 480 && h >= 100 && h != 320 && h <= 800;   // (480x320 is one that's turned)
			for (int k = 0; k < SIZES && !(solid && !(w & (w - 1)) && !(h & (h - 1))); k++) {
				// (So few phones were lower than 100 that it has to be just as high)
				if (w != sizes[k].width || h * (sizes[k].height < 100 ? 1 : png ? 3 : 2) < sizes[k].height || h > sizes[k].height) {
					continue;
				}
				bool const wider = best < 0 || w > sizes[best].width, same = !wider && w == sizes[best].width, just = h == sizes[k].height;
				bool const nearer = same && !exact && abs(sizes[k].height - h) < abs(sizes[best].height - h);
				if (wider || nearer || (same && just && (!exact || h > sizes[best].height))) {
					best = k;
					exact = just;
				}
				if (w == sizes[best].width) {
					loose = solid || !png || (loose && !wider);
				}
				highest = wider || (w == sizes[best].width && h > highest) ? h : highest;
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	if (turned && middle > 1 && middle > small && !large) {
		*wide = true;
		return -1;
	}
	for (int k = 0; turned && small > 1 && !large && k < SIZES; k++) {
		if (sizes[k].width == 320 && sizes[k].height == 240) {
			return k;
		}
	}
	if (best >= 0 && !exact && sizes[best].width == 120 && more) {
		return -1;   // (few phones were that narrow, and there's a picture that wouldn't go on one)
	}
	for (int i = 0; best >= 0 && !exact && (highest * 4 < sizes[best].height * 3 || (loose && highest + 4 < sizes[best].height)) && i < 3; i++) {
		for (int k = 0; k < SIZES && sizes[best].width == often[i].width; k++) {
			if (sizes[k].width == often[i].width && sizes[k].height == often[i].height && highest <= often[i].height) {
				return k;
			}
		}
	}
	return best;
}

// Whether the game drew one of its pictures whole that doesn't fit this screen at all: it's not for one as small as that
static bool tooSmall(const struct Package* package, const struct Drawn* d, int width, int height) {
	for (int k = 0; k < DRAWN_PICTURES; k++) {   // (it also drew one as big as this screen, which says more)
		if (d->pictures[k].count > 5 && exactly(&d->pictures[k], width, height)) {
			return false;
		}
	}
	mz_zip_archive zip = { 0 };
	bool is = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return false;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && !is; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const data = malloc((size_t) about.m_uncomp_size);
		int w, h;
		if (data && mz_zip_reader_extract_to_mem(&zip, i, data, (size_t) about.m_uncomp_size, 0) && measure(data, (size_t) about.m_uncomp_size, &w, &h) &&
				w > width + width / 4 && h > height / 2) {
			for (int k = 0; k < DRAWN_PICTURES; k++) {
				is |= d->pictures[k].count > 5 && d->pictures[k].width == w && d->pictures[k].height == h && !tiled(d->pictures, &d->pictures[k]);
			}
		}
		free(data);
	}
	mz_zip_reader_end(&zip);
	return is;
}

// Past the questions games start with: the left soft key, then fire now and again
static uint32_t trialKeys(int frame) {
	return frame >= 200 && frame < 206 ? 1u << KEY_SOFT_LEFT : frame >= 300 && frame % 50 < 6 ? 1u << KEY_FIRE : 0;
}

enum Words { NOTHING, NO_WORDS, WORDS, BARE_WORDS };
enum { MOST_COLORS = 256 };

static int colorsOf(const uint32_t* dots, size_t count) {
	uint32_t seen[MOST_COLORS];
	int n = 0;
	for (size_t i = 0; i < count && n < MOST_COLORS; i++) {
		int k = 0;
		while (k < n && seen[k] != dots[i]) {
			k++;
		}
		if (k == n) {
			seen[n++] = dots[i];
		}
	}
	return n;
}

// What was seen of a game on a screen: each trial is made once, as it always ends the same. So it doesn't matter which
// thread makes it, or when: some are made ahead, on other cores, for the screen that seems likely
enum Trial { STANDS, DARK, ASKS, BLANK, MAKER };
static struct Tried {
	enum Trial trial;
	int layout, width, height, more;
	bool started, done, is, ended;
	enum Words words;
	int colors, painted;
	enum KeyLayout maker;
	struct Drawn* drawn;
} trials[96];
static pthread_mutex_t trialsLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t trialEnds = PTHREAD_COND_INITIALIZER;
static bool stopped;           // the player left: everything ends
static bool enough;            // the size is found: the ones made ahead are no longer wanted, but for the keys on that screen
static int foundWidth, foundHeight;
static uint32_t trialsOf;     // the .jar the keys were tried for, 0 for none
static bool sizing;           // (only the thread that asks for the size and keys looks at these two)
static _Thread_local bool helping;                // this thread makes them ahead
static _Thread_local const struct Tried* ahead;   // the one it's at

// A frame of a trial. One that's no longer wanted ends there, as if the game had: nobody reads what it found
static void play(struct Phone* phone, const struct PhoneInput* input, int32_t budget) {
	pthread_mutex_lock(&trialsLock);
	bool const over = stopped || (ahead && enough && !(ahead->trial == MAKER && ahead->width == foundWidth && ahead->height == foundHeight));
	pthread_mutex_unlock(&trialsLock);
	if (over) {
		phone->vm->s->exited = 1;
		return;
	}
	phoneFrame(phone, input, budget);
}

// The trial's entry, done or for the one who asks to do: *mine is true then
static struct Tried* tried(enum Trial trial, int layout, int width, int height, int more, bool* mine) {
	int const all = sizeof(trials) / sizeof(*trials);
	pthread_mutex_lock(&trialsLock);
	int i = 0, room = all - 1;
	while (i < all && !(trials[i].started && trials[i].trial == trial && trials[i].layout == layout && trials[i].width == width &&
		trials[i].height == height && trials[i].more == more)) {
		room = !trials[i].started && i < room ? i : room;
		i++;
	}
	bool const there = i < all;
	i = there ? i : room;
	struct Tried* const t = &trials[i];
	*mine = !there;   // (the last one is for any that are too many)
	if (*mine) {
		free(t->drawn);
		*t = (struct Tried) { .trial = trial, .layout = layout, .width = width, .height = height, .more = more, .started = true };
	}
	ahead = *mine && helping ? t : ahead;
	while (!*mine && !t->done) {
		pthread_cond_wait(&trialEnds, &trialsLock);
	}
	pthread_mutex_unlock(&trialsLock);
	return t;
}

static void endTrial(struct Tried* t) {
	pthread_mutex_lock(&trialsLock);
	t->done = true;
	pthread_cond_broadcast(&trialEnds);
	pthread_mutex_unlock(&trialsLock);
}

static uint32_t jarSum(const struct PhoneConfig* config) {
	return (uint32_t) mz_crc32(MZ_CRC32_INIT, config->package->jar, config->package->jarSize) | 1;
}

static void forgetTrials(uint32_t of) {
	for (int i = 0; i < (int) (sizeof(trials) / sizeof(*trials)); i++) {
		// (What its keys do on the screen that was found is asked next)
		if (!of || trials[i].trial != MAKER || !trials[i].done || trials[i].width != foundWidth || trials[i].height != foundHeight) {
			free(trials[i].drawn);
			trials[i] = (struct Tried) { 0 };
		}
	}
	trialsOf = of;
	enough = false;
}

void phoneTrialsStop(bool stop) {
	pthread_mutex_lock(&trialsLock);
	stopped = stop;
	pthread_mutex_unlock(&trialsLock);
	if (!stop) {
		forgetTrials(0);
	}
}

// All that's made ahead at the same time may take this many MB together: with what the asking thread takes, it's under 300
enum { HELPERS = 3, MOST_LATE = 8, MOST_TAKEN = 230 };
struct Job { enum Trial trial; int width, height, more; };
static struct Ahead {
	struct PhoneConfig config;
	pthread_t threads[HELPERS];
	int count, next, made, taken;
	struct Job jobs[64];
} helpers;

static void* helper(void* unused);

// Questions that are likely to follow, to whoever's free: from the likeliest on
static void makeAhead(const struct PhoneConfig* config, const struct Job* jobs, int count) {
	pthread_mutex_lock(&trialsLock);
	if (!helpers.count) {
		helpers.config = *config;
		helpers.config.print = NULL;
		helpers.config.log = NULL;
		helpers.next = helpers.made = helpers.taken = 0;
	}
	for (int i = 0; i < count && helpers.made < (int) (sizeof(helpers.jobs) / sizeof(*helpers.jobs)); i++) {
		helpers.jobs[helpers.made++] = jobs[i];
	}
	pthread_cond_broadcast(&trialEnds);
	pthread_mutex_unlock(&trialsLock);
	long const cores = sysconf(_SC_NPROCESSORS_ONLN);
	while (helpers.count < HELPERS && helpers.count + 1 < cores && !pthread_create(&helpers.threads[helpers.count], NULL, helper, NULL)) {
		helpers.count++;
	}
}

static bool wholeOf(const struct PhoneConfig* config, int* width, int* height);

// What mostly follows once a size seems right. The keys take longest, so they're first: on the screen it's most likely to end
// at, as a wide one that's lower than the big phones' is often turned, and a bigger one that it has pictures for is taken
static void lookAhead(const struct PhoneConfig* config, int w, int h) {
	int wide = w, high = h;
	if (wholeOf(config, &wide, &high)) {
		struct Job const jobs[] = {
			{ MAKER, wide, high, 0 }, { DARK, wide, high, 0 }, { STANDS, w, h, 0 }, { DARK, w, h, 0 }, { STANDS, wide, high, 0 }, { STANDS, w, h, MOST_LATE },
			{ STANDS, h, w, 0 }, { STANDS, wide, high, MOST_LATE }, { MAKER, w, h, 0 },
		};
		makeAhead(config, jobs, sizeof(jobs) / sizeof(*jobs));
		return;
	}
	if (w > h && h < 240) {
		struct Job const jobs[] = {
			{ MAKER, w, h, 0 }, { MAKER, h, w, 0 }, { DARK, w, h, 0 }, { STANDS, w, h, 0 }, { STANDS, h, w, 0 }, { DARK, h, w, 0 }, { STANDS, w, h, MOST_LATE },
		};
		makeAhead(config, jobs, sizeof(jobs) / sizeof(*jobs));
		return;
	}
	struct Job const jobs[] = {
		{ MAKER, w, h, 0 }, { STANDS, w, h, 0 }, { DARK, w, h, 0 }, { STANDS, w, h, MOST_LATE }, { STANDS, h, w, 0 },
	};
	makeAhead(config, jobs, sizeof(jobs) / sizeof(*jobs));
}

static void endHelpers(int width, int height) {
	pthread_mutex_lock(&trialsLock);
	enough = true;
	foundWidth = width;
	foundHeight = height;
	pthread_cond_broadcast(&trialEnds);
	pthread_mutex_unlock(&trialsLock);
	while (helpers.count) {
		pthread_join(helpers.threads[--helpers.count], NULL);
	}
}

// Whether the game does nothing but show one thing on this screen, whatever's pressed: "turn your phone", say.
// words: whether that's no more than words, with no picture a quarter as high as the screen, or none at all
// colors: how many it has there, up to MOST_COLORS
// painted: how much of it isn't the corner's color, in hundredths
static bool standsTried(const struct PhoneConfig* config, int width, int height, int late, enum Words* words, int* colors, int* painted) {
	struct PhoneConfig trial = *config;
	trial.width = width;
	trial.height = height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	size_t const pixels = (size_t) (trial.width * trial.height);
	uint32_t* const first = malloc(pixels * sizeof(*first));
	struct Drawn* const drawn = calloc(1, sizeof(*drawn));
	bool same = phone && first && drawn;
	bool small = true, plain = true;
	int since = STILL_FRAMES;
	for (int frame = 0; frame < since + FRAMES - STILL_FRAMES && same && !phone->vm->s->exited; frame++) {
		// (The left soft key more than once, too: a question can come late)
		uint32_t const keys = trialKeys(frame) | (frame >= 300 && (frame + 25) % 50 < 6 ? 1u << KEY_SOFT_LEFT : 0);
		play(phone, &(struct PhoneInput) { .keys = keys }, BUDGET);
		same = frame <= STILL_FRAMES || !memcmp(first, phone->state->screen, pixels * sizeof(*first));
		// (What it stays at can come after a logo, or a long wait, and fade in)
		if (frame == STILL_FRAMES || (!same && late-- > 0)) {
			same = true;
			since = frame;
			memcpy(first, phone->state->screen, pixels * sizeof(*first));
			memset(drawn, 0, sizeof(*drawn));
			drawn->watched = true;
			phone->drawn = drawn;
		}
	}
	for (int i = 0; same && i < DRAWN_PICTURES && drawn->pictures[i].count; i++) {
		small &= drawn->pictures[i].height * 4 < height;
	}
	for (size_t i = 1; same && i < pixels && plain; i++) {
		plain = first[i] == first[0];   // (nothing there at all: it's not done loading)
	}
	bool const gone = phone && phone->vm->s->exited;
	same = same && !gone;
	*words = gone || (same && plain) ? NOTHING : !same || !small ? NO_WORDS : drawn->pictures[0].count ? WORDS : BARE_WORDS;
	*colors = same ? colorsOf(first, pixels) : 0;
	size_t other = 0;
	for (size_t i = 0; same && i < pixels; i++) {
		other += first[i] != first[0];
	}
	*painted = (int) (other * 100 / pixels);
	if (phone) {
		phone->drawn = NULL;
	}
	phoneClose(phone);
	free(first);
	free(drawn);
	return same;
}

static bool standsLate(const struct PhoneConfig* config, int width, int height, int late, enum Words* words, int* colors, int* painted) {
	bool mine;
	struct Tried* const t = tried(STANDS, config->layout, width, height, late, &mine);
	if (mine) {
		t->is = standsTried(config, width, height, late, &t->words, &t->colors, &t->painted);
		endTrial(t);
	}
	*words = t->words;
	*colors = t->colors;
	*painted = t->painted;
	return t->is;
}

static bool stands(const struct PhoneConfig* config, int width, int height, enum Words* words, int* colors, int* painted) {
	return standsLate(config, width, height, 0, words, colors, painted);
}

static bool still(const struct PhoneConfig* config, int width, int height) {
	enum Words words;
	int colors, painted;
	return stands(config, width, height, &words, &colors, &painted);
}

// Whether a game leaves this screen all one colour: some wait for the screen to be as high as it's on their phone
static bool blankTried(const struct PhoneConfig* config, int width, int height) {
	struct PhoneConfig trial = *config;
	trial.width = width;
	trial.height = height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	bool plain = phone;
	for (int frame = 0; frame < FRAMES && plain && !phone->vm->s->exited; frame++) {
		play(phone, &(struct PhoneInput) { .keys = trialKeys(frame) }, BUDGET);
		for (int i = 1; i < width * height && plain; i++) {
			plain = phone->state->screen[i] == phone->state->screen[0];
		}
	}
	plain = plain && !phone->vm->s->exited;
	phoneClose(phone);
	return plain;
}

static bool blank(const struct PhoneConfig* config, int width, int height) {
	bool mine;
	struct Tried* const t = tried(BLANK, config->layout, width, height, 0, &mine);
	if (mine) {
		t->is = blankTried(config, width, height);
		endTrial(t);
	}
	return t->is;
}

// A game with a small board in the middle can have a picture to go around it, for the one screen it's as big as. A
// game that puts everything together in a picture first, as big as any screen, isn't asked.
static int surrounded(const struct PhoneConfig* config, int board, struct Drawn* d) {
	for (int i = 0; i < DRAWN_PICTURES && d->pictures[i].count; i++) {
		if (d->pictures[i].width == WIDE && d->pictures[i].height == HIGH) {
			return board;
		}
	}
	int k = 0;
	while (sizes[k].width != 176 || sizes[k].height != 208) {   // (by far the commonest that such games had one for)
		k++;
	}
	if (sizes[k].width <= sizes[board].width || sizes[k].height <= sizes[board].height) {
		return board;
	}
	struct PhoneConfig trial = *config;
	trial.width = sizes[k].width;
	trial.height = sizes[k].height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	bool full = false;
	memset(d, 0, sizeof(*d));
	if (phone) {
		phone->drawn = d;
	}
	for (int frame = 0; phone && frame < FRAMES && !full && !phone->vm->s->exited; frame++) {
		play(phone, &(struct PhoneInput) { .keys = trialKeys(frame) }, BUDGET);
		for (int i = 0; i < DRAWN_PICTURES && d->pictures[i].count; i++) {
			full |= !d->pictures[i].x && !d->pictures[i].y && d->pictures[i].width == trial.width && d->pictures[i].height == trial.height;
		}
	}
	phoneClose(phone);
	return full ? k : board;
}

static bool startsWith(const char* text, const char* start) {
	for (; *start; text++, start++) {
		if ((*text | 32) != *start) {
			return false;
		}
	}
	return true;
}

static bool sized(const struct Package* package, const char* wide, const char* high, int* width, int* height) {
	char value[2][64];
	if (!packageAttribute(package, wide, value[0], sizeof(value[0])) || !packageAttribute(package, high, value[1], sizeof(value[1]))) {
		return false;
	}
	int const w = atoi(value[0]), h = atoi(value[1]);
	if (w < 96 || w > 800 || h < 64 || h > 800) {
		return false;
	}
	*width = w;
	*height = h;
	return true;
}

// The screen of the phone it was sold for, by what LG had added. The same game's sold for others, so what it draws goes first
static bool soldFor(const struct Package* package, int* width, int* height) {
	return sized(package, "LGE-MIDlet-TargetLCD-Width", "LGE-MIDlet-TargetLCD-Height", width, height) ||
		sized(package, "LGE-TargetLCD-Width", "LGE-TargetLCD-Height", width, height) || sized(package, "LGE-MIDlet-Width", "LGE-MIDlet-Height", width, height);
}

// What the game's own attributes say: true for its size, or else whether it's for a phone that's turned
static bool stated(const struct Package* package, int* width, int* height, bool* turned, bool* upright) {
	static const char* const measures[] = { "Nokia-MIDlet-Original-Display-Size", "SEMC-Screen-Size" };
	static const char* const ways[] = { "Nokia-MIDlet-App-Orientation", "MIDlet-ScreenMode" };
	char value[64];
	for (int i = 0; i < 2; i++) {
		int w = 0, h = 0;
		if (packageAttribute(package, measures[i], value, sizeof(value)) && sscanf(value, "%4d , %4d", &w, &h) == 2 && w >= 96 && w <= 800 && h >= 64 && h <= 800) {
			*width = w;
			*height = h;
			return true;
		}
	}
	if (sized(package, "Glu-Screen_Width_Fixed", "Glu-Screen_Height_Fixed", width, height) || sized(package, "Device-Display-Width", "Device-Display-Height", width, height)) {
		return true;
	}
	*turned = *upright = false;
	for (int i = 0; i < 2 && !*turned; i++) {
		if (packageAttribute(package, ways[i], value, sizeof(value))) {
			*turned = startsWith(value, "landscape");
			*upright = startsWith(value, "portrait");
		}
	}
	return false;
}

static int two(const uint8_t* d) {
	return d[0] << 8 | d[1];
}

// Whether a screen of the game's own in this class has methods for its width and height that just give a number
static bool answers(const uint8_t* d, size_t size, int* width, int* height) {
	static const char* const screens[] = { "javax/microedition/lcdui/Canvas", "javax/microedition/lcdui/game/GameCanvas", "com/nokia/mid/ui/FullCanvas" };
	if (size < 24 || memcmp(d, "\xCA\xFE\xBA\xBE", 4)) {
		return false;
	}
	int const count = two(d + 8);
	uint32_t* const at = calloc((size_t) count + 1, sizeof(*at));
	size_t p = 10;
	int answer[2] = { 0 };
	bool good = at;
	for (int i = 1; good && i < count; i++) {
		static const uint8_t sizes[19] = { 0, 0, 0, 5, 5, 9, 9, 3, 3, 5, 5, 5, 5, 0, 0, 4, 3, 5, 5 };
		at[i] = (uint32_t) p;
		int const tag = p + 3 <= size ? d[p] : 0;
		size_t const n = tag == 1 ? 3 + (size_t) two(d + p + 1) : tag < 19 ? sizes[tag] : 0;
		i += tag == 5 || tag == 6;
		p += n;
		good = n && p + 8 <= size;
	}
#define TEXT(i, text) ((i) > 0 && (i) < count && at[i] && d[at[i]] == 1 && (size_t) two(d + at[i] + 1) == strlen(text) && !memcmp(d + at[i] + 3, text, strlen(text)))
	int const above = good ? two(d + p + 4) : 0;
	bool screen = false;
	for (int i = 0; i < 3 && good && above > 0 && above < count && at[above] && d[at[above]] == 7; i++) {
		screen |= TEXT(two(d + at[above] + 1), screens[i]);
	}
	good = good && screen;
	p += good ? 8 + 2 * (size_t) two(d + p + 6) : 0;
	for (int kind = 0; good && kind < 2; kind++) {   // (its fields, then its methods)
		int const members = p + 2 <= size ? two(d + p) : 0;
		p += 2;
		for (int m = 0; good && m < members; m++) {
			good = p + 8 <= size;
			int const name = good ? two(d + p + 2) : 0, type = good ? two(d + p + 4) : 0, more = good ? two(d + p + 6) : 0;
			p += 8;
			for (int a = 0; good && a < more; a++) {
				good = p + 6 <= size;
				size_t const length = good ? (size_t) two(d + p + 2) << 16 | (size_t) two(d + p + 4) : 0;
				good = good && length <= size - p - 6;
				const uint8_t* const code = d + p + 14;
				if (good && kind && length >= 12 && TEXT(two(d + p), "Code") && TEXT(type, "()I") && !d[p + 10] && !d[p + 11] && !d[p + 12]) {
					int const n = d[p + 13], value = n == 4 && code[0] == 0x11 && code[3] == 0xAC ? two(code + 1) : n == 3 && code[0] == 0x10 && code[2] == 0xAC ? code[1] : 0;
					answer[0] = TEXT(name, "getWidth") ? value : answer[0];
					answer[1] = TEXT(name, "getHeight") ? value : answer[1];
				}
				p += 6 + length;
			}
		}
	}
#undef TEXT
	free(at);
	if (!good || answer[0] < 96 || answer[0] > 800 || answer[1] < 64 || answer[1] > 800) {
		return false;
	}
	*width = answer[0];
	*height = answer[1];
	return true;
}

// A game made for one phone can say how big its screen is in the place of the phone's own answer
static bool answered(const struct Package* package, int* width, int* height) {
	mz_zip_archive zip = { 0 };
	bool found = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return false;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && !found; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size > 1 << 20 || !strstr(about.m_filename, ".class")) {
			continue;
		}
		size_t const size = (size_t) about.m_uncomp_size;
		uint8_t* const d = malloc(size + 1);
		found = d && mz_zip_reader_extract_to_mem(&zip, i, d, size, 0) && answers(d, size, width, height);
		free(d);
	}
	mz_zip_reader_end(&zip);
	return found;
}

// It drew a screen of this size and next to nothing else, and has a picture just as big
static bool certain(const struct Drawn* d, int best) {
	int all = 0, just = 0;
	bool whole = false;
	for (int i = 0; i < DRAWN_BOXES && d->boxes[i].count; i++) {
		all += d->boxes[i].count;
		just += !d->boxes[i].x0 && !d->boxes[i].y0 && d->boxes[i].x1 == sizes[best].width && d->boxes[i].y1 == sizes[best].height ? d->boxes[i].count : 0;
	}
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		whole |= d->pictures[i].count && !d->pictures[i].x && !d->pictures[i].y && exactly(&d->pictures[i], sizes[best].width, sizes[best].height);
	}
	return whole && just > 50 && just * 20 > all * 19;
}

// Whether the game writes on this screen that the phone should be turned, and then waits: others say it to a player whose
// phone can be, or have the words in their story, and go on when keys are pressed
static bool asksTried(const struct PhoneConfig* config, int width, int height) {
	struct PhoneConfig trial = *config;
	trial.width = width;
	trial.height = height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	struct Drawn* const drawn = calloc(1, sizeof(*drawn));
	bool waits = false;   // the words were in what it showed last
	int changed = 0;
	if (phone && drawn) {
		phone->mute = true;
		phone->drawn = drawn;
		drawn->watched = true;
		uint32_t before = 0;
		for (int frame = 0; frame < FRAMES && !phone->vm->s->exited; frame++) {
			play(phone, &(struct PhoneInput) { .keys = trialKeys(frame) }, BUDGET);
			uint32_t now = 0;
			for (int i = 0; i < width * height; i++) {
				now = (now ^ phone->state->screen[i]) * 16777619;
			}
			if (now != before) {
				waits = drawn->turn;
				drawn->turn = false;
				changed = frame;
			}
			before = now;
		}
		phone->drawn = NULL;
	}
	bool const turn = !phone || !drawn || (waits && changed < FRAMES / 2) || phone->vm->s->exited;
	phoneClose(phone);
	free(drawn);
	return turn;
}

static bool asks(const struct PhoneConfig* config, int width, int height) {
	bool mine;
	struct Tried* const t = tried(ASKS, config->layout, width, height, 0, &mine);
	if (mine) {
		t->is = asksTried(config, width, height);
		endTrial(t);
	}
	return t->is;
}

static bool drawnFor(const struct PhoneConfig* config, bool turned, bool upright, int* width, int* height, bool* sure, bool* turn, uint64_t* shown) {
	struct PhoneConfig trial = *config;
	trial.width = WIDE;
	trial.height = HIGH;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	struct Drawn* const drawn = calloc(1, sizeof(*drawn));
	int best = -1, lead = 0, before = -1, begun = -1;
	bool fits = false, middle = false, moved = false;
	uint32_t* const first = malloc(WIDE * HIGH * sizeof(*first));
	if (phone && drawn && first) {
		phone->drawn = drawn;
		for (int frame = 0; frame < (best < 0 && !fits ? MORE_FRAMES : FRAMES) && !phone->vm->s->exited; frame++) {
			struct PhoneInput const in = { .keys = trialKeys(frame) };
			play(phone, &in, BUDGET);
			if (frame == LEAST_FRAMES) {
				memcpy(first, phone->state->screen, WIDE * HIGH * sizeof(*first));
			}
			if (frame >= LEAST_FRAMES && frame % 30 == 0) {
				moved |= memcmp(first, phone->state->screen, WIDE * HIGH * sizeof(*first)) != 0;
				best = judged(drawn, &lead, &middle);
				fits = fitsWidth(drawn);
				// (It'll most likely be that one in the end: what comes next needn't wait)
				if (best >= 0 && best == before && best != begun) {
					begun = best;
					lookAhead(config, sizes[best].width, sizes[best].height);
				}
				before = best;
				if (best >= 0 && lead > 400 && !middle) {
					moved = true;   // (not known, but it draws for one size)
					break;
				}
			}
		}
		best = judged(drawn, &lead, &middle);
		fits = fitsWidth(drawn);
	}
	*sure = best >= 0 && drawn && certain(drawn, best);
	*turn = drawn && drawn->turn;
	bool const boxed = best >= 0;   // it kept to a screen of this size on a bigger one
	bool const solid = phone && phone->vm->asked;
	for (int i = 0; drawn && i < DRAWN_PICTURES; i++) {
		int const size = drawn->pictures[i].count && !drawn->pictures[i].x && !drawn->pictures[i].y ? sizeOf(drawn->pictures[i].width, drawn->pictures[i].height) : -1;
		*shown |= size >= 0 ? (uint64_t) 1 << size : 0;
	}
	int highest = 0;   // of the pictures it showed for more than a moment
	for (int i = 0; drawn && i < DRAWN_PICTURES && drawn->pictures[i].count; i++) {
		highest = drawn->pictures[i].count > 5 && drawn->pictures[i].height > highest ? drawn->pictures[i].height : highest;
	}
	phoneClose(phone);
	free(first);
	best = best >= 0 && drawn ? framed(drawn, inside(drawn, behind(drawn, best))) : best;
	best = best >= 0 && drawn ? centred(drawn, best) : best;
	best = best >= 0 && drawn ? bordered(drawn, best) : best;
	int const tall = best >= 0 && drawn && sizes[best].width == sizes[best].height ? turnedBack(drawn, sizes[best].width) : 0;
	if (tall) {
		*width = sizes[best].width;
		*height = tall;
		free(drawn);
		return true;
	}
	bool wide = false, corner = false;   // (a size few phones had, so only for a game that says it's turned, or draws nothing else to go by)
	for (int i = 0; drawn && i < DRAWN_PICTURES; i++) {
		if (drawn->pictures[i].count > 5 && exactly(&drawn->pictures[i], 400, 240)) {
			corner |= !drawn->pictures[i].x && !drawn->pictures[i].y;
			wide |= corner || turned;
		}
	}
	for (int i = 0; best < 0 && drawn && i < DRAWN_PICTURES; i++) {   // (few phones had this one, but nothing else is as big)
		const struct Placed* const p = &drawn->pictures[i];
		if (p->count > 5 && exactly(p, 208, 320) && ((!p->x && !p->y) || (p->x == (WIDE - 208) / 2 && p->y == (HIGH - 320) / 2))) {
			free(drawn);
			*width = 208;
			*height = 320;
			return true;
		}
	}
	int const lower = best < 0 && drawn ? low(drawn) : -1;   // (unless it has pictures for a wider one)
	best = best < 0 && drawn ? between(drawn) : best;
	best = best < 0 && drawn ? placed(drawn, fits) : best;
	best = best < 0 && drawn && !fits ? within(drawn) : best;
	for (int i = 0; best < 0 && drawn && i < DRAWN_PICTURES; i++) {   // (made for a screen higher than the trial's)
		if (drawn->fills[i].count > 5 && !drawn->fills[i].x && !drawn->fills[i].y && drawn->fills[i].width == 480 && drawn->fills[i].height == 800) {
			free(drawn);
			*width = 480;
			*height = 800;
			return true;
		}
	}
	for (int i = 0; turned && drawn && i < DRAWN_PICTURES; i++) {
		if (drawn->fills[i].count > 5 && !drawn->fills[i].x && !drawn->fills[i].y && drawn->fills[i].width == 400 && drawn->fills[i].height == 240) {
			free(drawn);
			*width = 400;
			*height = 240;
			return true;
		}
	}
	best = best >= 0 && middle && drawn ? surrounded(config, best, drawn) : best;
	if (best < 0 && corner && !fits) {
		free(drawn);
		*width = 400;
		*height = 240;
		return true;
	}
	if (best < 0 && soldFor(config->package, width, height)) {
		free(drawn);
		return true;
	}
	bool big = false;
	if (best < 0 && !fits) {
		best = pictured(config->package, solid, turned, &big, &wide);
		best = best >= 0 && sizes[best].width < 240 && drawn && tooSmall(config->package, drawn, sizes[best].width, sizes[best].height) ? -1 : best;
	}
	free(drawn);
	best = lower >= 0 && (best < 0 || sizes[best].width <= sizes[lower].width) ? lower : best;
	int const looked = best;
	if (best < 0 || best != begun) {
		lookAhead(config, best >= 0 ? sizes[best].width : turned ? wide ? 400 : 640 : 240, best >= 0 ? sizes[best].height : turned ? wide ? 240 : 360 : 320);
	}
	// (A game for an upright phone can have a picture for one that's turned, and draw it on any screen but its own. One
	// that waits for a key does so on both)
	for (int k = 0; best >= 0 && k < SIZES; k++) {
		if (sizes[best].width > sizes[best].height && sizes[k].width == sizes[best].height && sizes[k].height == sizes[best].width && still(config, sizes[best].width, sizes[best].height) && !still(config, sizes[k].width, sizes[k].height)) {
			best = k;
			break;
		}
	}
	// (Or has no more than a line of words to show on the wide one, and a screen full on the upright one. The words can be a
	// picture when it says it's for an upright phone)
	for (int k = 0; best >= 0 && !turned && sizes[best].width > sizes[best].height && k < SIZES; k++) {
		if (sizes[k].width == sizes[best].height && sizes[k].height == sizes[best].width) {
			enum Words words;
			int colors, more, here, there;
			if (stands(config, sizes[best].width, sizes[best].height, &words, &colors, &here) && (words >= WORDS || upright) && here <= 15 &&
					(!stands(config, sizes[k].width, sizes[k].height, &words, &more, &there) ? words == NO_WORDS :
					there > 2 * here && (there >= (boxed ? 50 : 25) || (upright && more > 64 && more > 4 * colors)))) {
				best = k;
			}
			break;
		}
	}
	if (best >= 0) {
		*width = sizes[best].width;
		*height = sizes[best].height;
		if (best != looked) {
			lookAhead(config, *width, *height);
		}
	} else if (turned) {
		*width = wide ? 400 : 640;   // most of those that say so were for phones like the second
		*height = wide ? 240 : 360;
	} else if (big) {
		*width = 480;
		*height = 800;
		return true;
	}
	// (Some that say so are for any phone, so what was found stays unless the game waits there to be turned)
	if (best >= 0 && turned && *width < *height && ((still(config, *width, *height) && !still(config, *height, *width)) ||
			(asks(config, *width, *height) && !asks(config, *height, *width)))) {
		int const w = *width;
		*width = *height;
		*height = w;
	}
	// One that did nothing at all may be waiting for that too, without saying so
	int const w = best >= 0 || turned ? *width : 240, h = best >= 0 || turned ? *height : 320;
	bool const idle = !moved && !turned, few = highest * 4 < h;
	enum Words words = NO_WORDS, there = NOTHING;
	int colors = 0, more = 0, painted;
	bool const stood = (idle || few) && stands(config, w, h, &words, &colors, &painted);
	if (idle && stood && !upright && !still(config, h, w)) {
		*width = best >= 0 ? h : 640;
		*height = best >= 0 ? w : 360;
		return true;
	}
	// (One that says it's for an upright phone, and has just a sign to turn it there)
	if (upright && stood && w < h && words >= WORDS && painted <= 15) {
		int full;
		if (!stands(config, h, w, &there, &more, &full) ? there == NO_WORDS : full >= 50) {
			*width = h;
			*height = w;
			return true;
		}
	}
	static const int others[][2] = { { 240, 320 }, { 360, 640 }, { 176, 208 }, { 128, 160 } };
	for (int i = 0; i < 4 && best >= 0 && !turned && h < 320 && blank(config, w, h); i++) {
		if ((others[i][0] != w || others[i][1] != h) && !blank(config, others[i][0], others[i][1])) {
			*width = others[i][0];
			*height = others[i][1];
			return true;
		}
	}
	// Or it asks, in words, for a screen where it'd have a picture to show. What it says is to turn the phone, but some
	// say so on any that isn't just as wide as theirs
	// (With a picture seen before, the letters can be pictures too, but the turned screen has to have far more to see)
	if (stood && (best < 0 || w != h || (few && words == BARE_WORDS)) && (few ? words >= WORDS : words != NOTHING)) {
		int const tries[][2] = { { h, w }, { 640, 360 }, { 360, 640 }, { 240, 320 }, { 176, 208 }, { 128, 160 }, { 320, 240 }, { 240, 298 }, { 208, 208 }, { h, w } };
		struct Job jobs[sizeof(tries) / sizeof(*tries)];
		int count = 0;
		for (size_t i = best < 0; i < (few && !boxed ? sizeof(tries) / sizeof(*tries) : 0); i++) {
			if ((tries[i][0] != w || tries[i][1] != h) && (i <= 2 || i == 9 || words == BARE_WORDS) && !(upright && tries[i][0] > tries[i][1])) {
				jobs[count++] = (struct Job) { STANDS, tries[i][0], tries[i][1], 0 };
			}
		}
		makeAhead(config, jobs, count);
		for (size_t i = best < 0; i < (few && !boxed ? sizeof(tries) / sizeof(*tries) : 1); i++) {   // (the one turned comes last when it was a guess)
			bool const common = i > 2 && i < 9;
			if (upright && tries[i][0] > tries[i][1]) {
				continue;
			}
			if ((tries[i][0] != w || tries[i][1] != h) && (!common || words == BARE_WORDS) && (stands(config, tries[i][0], tries[i][1], &there, &more, &painted), there == NO_WORDS) &&
					(few || (more > 64 && more > 4 * colors))) {
				*width = tries[i][0];
				*height = tries[i][1];
				return true;
			}
		}
	}
	return best >= 0 || turned;
}

// Many games keep their pictures in files of their own, one after the other. The widest PNG there that's as wide as one
// of the phones is just as wide as the game's own screen in nine of ten for 176 and 208, and in five of six for 128 and
// 240 (counted in 212 games whose size is known otherwise). Of other widths it's no better than a guess, and nor is it
// in a game that has such a picture in a file for itself, as that has been looked at and didn't tell
static void packedIn(const struct Package* package, int* width, int* height) {
	static const struct { int width, least, most; } phones[] = { { 96, 65, 65 }, { 101, 80, 80 }, { 120, 130, 160 }, { 128, 116, 160 }, { 130, 130, 130 }, { 132, 176, 176 },
		{ 176, 144, 220 }, { 208, 208, 208 }, { 240, 240, 432 }, { 320, 240, 240 }, { 360, 640, 640 }, { 480, 800, 800 } };
	mz_zip_archive zip = { 0 };
	int wide = 0, high = 0;
	bool alone = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && !alone; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		size_t const size = (size_t) about.m_uncomp_size;
		uint8_t* const d = malloc(size);
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, size, 0)) {
			for (const uint8_t* at = d; (at = memchr(at, 0x89, (size_t) (d + size - at))) && d + size - at >= 33; at++) {
				int w, h;
				if (memcmp(at, "\x89PNG", 4) || !measure(at, (size_t) (d + size - at), &w, &h)) {
					continue;
				}
				for (size_t k = 0; k < sizeof(phones) / sizeof(*phones); k++) {
					if (w == phones[k].width && h * 3 >= phones[k].least && h <= phones[k].most) {
						alone |= at == d;
						high = w > wide || (w == wide && h > high) ? h : high;
						wide = w > wide ? w : wide;
					}
				}
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	if (!alone && (wide == 128 || wide == 176 || wide == 208 || wide == 240)) {
		*width = wide;
		*height = wide == 128 ? (high >= 116 && high <= 128 ? 128 : 160) : wide == 176 ? (high > 208 ? 220 : 208) : wide == 208 ? 208 : 320;   // (one that's higher than 320 is mostly scrolled)
	}
}

static bool dark(const struct PhoneConfig* config, int width, int height, int row, bool* ended, struct Drawn* drawn);

// Whether there's a picture too big for the phones with small screens, that fits the next ones
static bool roomier(const struct Package* package) {
	mz_zip_archive zip = { 0 };
	bool is = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return false;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && !is; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const d = malloc((size_t) about.m_uncomp_size);
		int w, h;
		is = d && mz_zip_reader_extract_to_mem(&zip, i, d, (size_t) about.m_uncomp_size, 0) && measure(d, (size_t) about.m_uncomp_size, &w, &h) &&
			w > 128 && w <= 176 && h > 160 && h <= 220;
		free(d);
	}
	mz_zip_reader_end(&zip);
	return is;
}

// The screen a game that fits any was most likely made for, by the size of its .jar: the phones with small screens took small
// ones only. The commonest of 34,000 copies whose names say a size, for each size of .jar
static void likely(const struct PhoneConfig* config, int* width, int* height) {
	const struct Package* const package = config->package;
	char value[64];
	bool const first = packageAttribute(package, "MicroEdition-Profile", value, sizeof(value)) && strstr(value, "MIDP-1") && !strstr(value, "MIDP-2");
	// (What only Nokia's last phones read, and of those a few had small screens)
	bool const last = packageAttribute(package, "Nokia-MIDlet-On-Screen-Keypad", value, sizeof(value)) ||
		packageAttribute(package, "Nokia-MIDlet-App-Orientation", value, sizeof(value));
	size_t const kilobytes = package->jarSize >> 10;
	*width = first ? 176 : 240;
	*height = first ? 208 : 320;
	if (last) {
		return;
	}
	if (kilobytes < 130 && !roomier(package)) {
		*width = 128;
		*height = kilobytes < 64 ? 128 : 160;
	} else if (kilobytes < 165) {
		*width = 176;
		*height = first ? 208 : 220;
	}
}

static bool found(const struct PhoneConfig* config, int* width, int* height) {
	bool turned = false, upright = false;
	if (stated(config->package, width, height, &turned, &upright)) {
		return true;
	}
	int w, h;
	bool sure = false, turn = false;
	uint64_t shown = 0;   // the sizes it drew a picture of, from the corner on
	bool const known = drawnFor(config, turned, upright, width, height, &sure, &turn, &shown), told = answered(config->package, &w, &h);
	int const size = known ? sizeOf(*width, *height) : -1;
	// (Its answer can have room for a touch screen's keys that this copy doesn't draw)
	// (Or be for less than the picture it draws, when that's just as wide. One it only has in a file tells when there's
	// something of the game below what it answers)
	bool ended = false;
	bool const higher = told && known && *width == w && *height > h && ((size >= 0 && (shown >> size & 1)) ||
		(!dark(config, *width, *height, h, &ended, NULL) && !ended));
	if (told && !(known && (sure || (*width <= w && *height <= h) || higher))) {
		*width = w;
		*height = h;
	}
	if (!known && !told) {
		likely(config, width, height);
	}
	if (!known && !told) {
		w = *width;
		h = *height;
		packedIn(config->package, width, height);
		// (Not when all it has there is something to read, as "this screen isn't supported", and it goes on otherwise)
		enum Words words;
		int colors, painted;
		if ((*width != w || *height != h) && stands(config, *width, *height, &words, &colors, &painted) && words >= WORDS && !still(config, w, h)) {
			*width = w;
			*height = h;
		}
	}
	// (On the trial's screen it asked to be turned: any it doesn't say so on will do, if it does on what was found)
	if (turn && (known || told ? asks(config, *width, *height) : asks(config, WIDE, HIGH))) {
		int const tries[][2] = { { *height, *width }, { 640, 360 }, { 320, 240 }, { 400, 240 }, { 240, 320 }, { 360, 640 }, { 176, 208 }, { 208, 208 } };
		struct Job jobs[sizeof(tries) / sizeof(*tries)];
		int count = 0;
		for (size_t i = known || told ? 0 : 1; i < sizeof(tries) / sizeof(*tries); i++) {
			jobs[count++] = (struct Job) { ASKS, tries[i][0], tries[i][1], 0 };
		}
		makeAhead(config, jobs, count);
		for (size_t i = known || told ? 0 : 1; i < sizeof(tries) / sizeof(*tries); i++) {
			if (!asks(config, tries[i][0], tries[i][1])) {
				*width = tries[i][0];
				*height = tries[i][1];
				return true;
			}
		}
	}
	return known || told;
}

// Whether a game shows next to nothing on this screen (from this row on) once it has started, not even for a while. One
// that ends doesn't say
static bool darkTried(const struct PhoneConfig* config, int width, int height, int row, bool* ended, struct Drawn* drawn) {
	struct PhoneConfig trial = *config;
	trial.width = width;
	trial.height = height;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	if (phone && drawn) {
		drawn->watched = true;
		phone->drawn = drawn;
	}
	int seen = 0;
	for (int frame = 0; phone && frame < FRAMES && seen < 5 && !phone->vm->s->exited; frame++) {
		play(phone, &(struct PhoneInput) { .keys = trialKeys(frame) }, BUDGET);
		if (frame >= LEAST_FRAMES && frame % 20 == 0) {
			int i = row * width + 1;
			while (i < width * height && phone->state->screen[i] == phone->state->screen[row * width]) {
				i++;
			}
			seen += i < width * height;
		}
	}
	*ended = !phone || phone->vm->s->exited;
	phoneClose(phone);
	return seen < 5;
}

static bool dark(const struct PhoneConfig* config, int width, int height, int row, bool* ended, struct Drawn* drawn) {
	bool mine;
	struct Tried* const t = tried(DARK, config->layout, width, height, row, &mine);
	if (mine) {
		t->drawn = calloc(1, sizeof(*t->drawn));
		t->is = darkTried(config, width, height, row, &t->ended, t->drawn);
		endTrial(t);
	}
	if (drawn && t->drawn) {
		*drawn = *t->drawn;
	}
	*ended = t->ended;
	return t->is;
}

// Whether a game stays at a few words on this screen, and has far more to see on one that's turned. The words can be
// drawn with letters of its own, so what they say isn't known
static bool turnsAway(const struct PhoneConfig* config, int width, int height) {
	enum Words words;
	int colors, painted;
	bool ended;
	return standsLate(config, width, height, MOST_LATE, &words, &colors, &painted) && words >= WORDS && painted <= 15 &&
		(!standsLate(config, height, width, MOST_LATE, &words, &colors, &painted) ? words == NO_WORDS : painted >= 50) && !dark(config, height, width, 0, &ended, NULL) && !ended;
}

// Whether a game draws pictures just as big as a bigger phone's screen on this one, in the middle or from the corner on,
// so that they're cut off: it's for that phone then. (Smaller ones than these are cut off on the right screen too)
static bool outgrown(const struct Drawn* d, int* width, int* height) {
	static const int bigger[][2] = { { 208, 320 }, { 240, 320 }, { 240, 400 }, { 320, 480 }, { 480, 320 }, { 360, 640 }, { 640, 360 }, { 480, 800 }, { 800, 480 } };
	int const w = *width, h = *height;
	int most = 5, shown = 0;
	for (int i = 0; i < DRAWN_BOXES; i++) {
		shown += d->boxes[i].count;
	}
	most = shown / 8 > most ? shown / 8 : most;   // (A title can be for another phone than the game that comes after it)
	for (int i = 0; i < DRAWN_PICTURES; i++) {
		const struct Placed* const p = &d->pictures[i];
		int const high = p->width == 480 && p->height == 854 ? 800 : p->height;
		bool const corner = !p->x && !p->y, middle = abs(2 * p->x + p->width - w) <= 3 && abs(2 * p->y + p->height - h) <= 3;
		for (size_t k = 0; k < sizeof(bigger) / sizeof(*bigger) && (corner || middle); k++) {
			if (p->count > most && p->width == bigger[k][0] && high == bigger[k][1] && p->width >= w && high >= h && (p->width > w || high > h)) {
				most = p->count;
				*width = p->width;
				*height = high;
			}
		}
	}
	return *width != w || *height != h;
}

static bool chosen(const struct PhoneConfig* config, int* width, int* height) {
	bool const known = found(config, width, height);
	bool ended;
	struct Drawn* const drawn = calloc(1, sizeof(*drawn));
	bool const blank = dark(config, *width, *height, 0, &ended, drawn);
	bool const side = *width > *height && !blank && !ended && drawn && drawn->onSide >= 40 && drawn->onSide > 4 * drawn->upright;
	int w = *width, h = *height;
	bool const cut = !blank && !ended && !side && drawn && outgrown(drawn, &w, &h);
	free(drawn);
	bool over = false;
	if (cut && !dark(config, w, h, 0, &over, NULL) && !over) {
		*width = w;
		*height = h;
		return true;
	}
	// (Its wide pictures don't tell the size of a tall screen that's held sideways. It's for one if it also draws on the
	// part of it that the wide one doesn't have; others leave that empty)
	bool stopped = false;
	if (side && !dark(config, *height, *width, *height, &stopped, NULL) && !stopped) {
		int const wide = *width;
		*width = *height;
		*height = wide;
	}
	if (!blank || ended) {
		if (!blank && (*width > *height || (*width < *height && *height >= 320)) && turnsAway(config, *width, *height)) {
			int const wide = *height;
			*height = *width;
			*width = wide;
			return true;
		}
		return known;
	}
	// (Its keys can be ones only its maker's phones had, and it waits for one)
	struct PhoneConfig own = *config;
	own.width = *width;
	own.height = *height;
	own.layout = phoneMaker(&own);
	if (own.layout != config->layout && !dark(&own, *width, *height, 0, &ended, NULL)) {
		return known;
	}
	// (One where it goes on when keys are pressed is better than one with a sign to turn the phone. Of the big ones the
	// bigger comes first, as a picture that's cut off is worse than one with room around it. Not a wide one when the game
	// says it's for an upright phone: it can have a sign there, with no words, to turn it back)
	static const int others[][2] = { { 240, 320 }, { 176, 208 }, { 128, 160 }, { 640, 360 }, { 480, 800 }, { 360, 640 }, { 320, 240 } };
	int second = -1;
	bool turned = false, upright = false;
	stated(config->package, &w, &h, &turned, &upright);
	struct Job jobs[sizeof(others) / sizeof(*others)];
	int count = 0;
	for (int i = 0; i < (int) (sizeof(others) / sizeof(*others)); i++) {
		if (!upright || others[i][0] <= others[i][1]) {
			jobs[count++] = (struct Job) { DARK, others[i][0], others[i][1], 0 };
		}
	}
	makeAhead(config, jobs, count);
	for (int i = 0; i < (int) (sizeof(others) / sizeof(*others)); i++) {
		if ((others[i][0] == *width && others[i][1] == *height) || (upright && others[i][0] > others[i][1]) || dark(config, others[i][0], others[i][1], 0, &ended, NULL)) {
			continue;
		}
		if (!still(config, others[i][0], others[i][1])) {
			*width = others[i][0];
			*height = others[i][1];
			return true;
		}
		second = second < 0 ? i : second;
	}
	if (second >= 0) {
		*width = others[second][0];
		*height = others[second][1];
		return true;
	}
	// (Nothing to see for as long as this: only phones with big screens to touch read that it's for an upright one)
	if (upright && *width > *height) {
		*width = 360;
		*height = 640;
		return true;
	}
	return known;
}

// How many pictures of just this size it has
static int picturesOf(const struct Package* package, int width, int height) {
	mz_zip_archive zip = { 0 };
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return 0;
	}
	int count = 0;
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const d = malloc((size_t) about.m_uncomp_size);
		int w, h;
		count += d && mz_zip_reader_extract_to_mem(&zip, i, d, (size_t) about.m_uncomp_size, 0) && measure(d, (size_t) about.m_uncomp_size, &w, &h) && w == width && h == height;
		free(d);
	}
	mz_zip_reader_end(&zip);
	return count;
}

// Whether a game fills 480x360 of a wider screen, time and again, and never all of it
static bool narrower(const struct PhoneConfig* config) {
	struct Drawn* const d = calloc(1, sizeof(*d));
	bool ended, just = false;
	if (d && !dark(config, 640, 360, 0, &ended, d) && !ended) {
		for (int i = 0; i < DRAWN_PICTURES; i++) {
			just |= exactly(&d->fills[i], 480, 360) || exactly(&d->pictures[i], 480, 360);
		}
		for (int i = 0; i < DRAWN_PICTURES; i++) {
			just &= !exactly(&d->fills[i], 640, 360) && !exactly(&d->pictures[i], 640, 360);
		}
	}
	free(d);
	return just;
}

// Whether a game has pictures of the whole of a bigger screen, more than one and more than of the one that was found for it
static bool wholeOf(const struct PhoneConfig* config, int* width, int* height) {
	static const int whole[][2] = { { 176, 208 }, { 176, 220 }, { 208, 208 }, { 208, 320 }, { 220, 176 }, { 240, 320 }, { 320, 240 }, { 240, 400 }, { 400, 240 },
		{ 240, 432 }, { 320, 480 }, { 480, 320 }, { 352, 416 }, { 360, 640 }, { 640, 360 }, { 480, 800 }, { 800, 480 } };
	enum { SCREENS = sizeof(whole) / sizeof(*whole) };
	int count[SCREENS] = { 0 }, own = 1;
	mz_zip_archive zip = { 0 };
	if (!mz_zip_reader_init_mem(&zip, config->package->jar, config->package->jarSize, 0)) {
		return false;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size < 33 || about.m_uncomp_size > 1 << 20) {
			continue;
		}
		uint8_t* const d = malloc((size_t) about.m_uncomp_size);
		int w, h;
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, (size_t) about.m_uncomp_size, 0) && measure(d, (size_t) about.m_uncomp_size, &w, &h)) {
			own += w == *width && h == *height;
			for (int k = 0; k < SCREENS; k++) {
				count[k] += w == whole[k][0] && h == whole[k][1];
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	int best = -1;
	for (int k = 0; k < SCREENS; k++) {
		int const w = whole[k][0], h = whole[k][1];
		if (count[k] > own && w >= *width && h >= *height && 10 * w * h > 13 * *width * *height) {
			own = count[k];
			best = k;
		}
	}
	if (best >= 0) {
		*width = whole[best][0];
		*height = whole[best][1];
	}
	return best >= 0;
}

static bool painted(const struct PhoneConfig* config, int* width, int* height) {
	int w = *width, h = *height;
	if (!wholeOf(config, &w, &h)) {
		return false;
	}
	// (Not when it still draws a picture as big as the smaller one, from the corner on: it has them for several phones)
	bool ended = false, corner = false;
	struct Drawn* const d = calloc(1, sizeof(*d));
	lookAhead(config, w, h);
	bool const fits = d && !dark(config, w, h, 0, &ended, d) && !ended;
	for (int i = 0; fits && i < DRAWN_PICTURES; i++) {
		corner |= d->pictures[i].count && !d->pictures[i].x && !d->pictures[i].y && exactly(&d->pictures[i], *width, *height);
	}
	free(d);
	enum Words words;
	int colors, here;
	if (!fits || corner || (stands(config, w, h, &words, &colors, &here) && colors <= 4)) {
		return false;
	}
	*width = w;
	*height = h;
	return true;
}

static bool sizeFound(const struct PhoneConfig* config, int* width, int* height) {
	bool const known = chosen(config, width, height);
	// (Some wide phones were as high as the commonest, but not as wide)
	if (*width == 640 && *height == 360 && !picturesOf(config->package, 640, 360) && (picturesOf(config->package, 480, 360) > 1 || narrower(config))) {
		*width = 480;
		return true;
	}
	// (Nor was every phone to touch as big as Nokia's: pictures of a whole screen tell, held either way)
	if (*width * *height == 640 * 360 && picturesOf(config->package, 480, 320) > 1 && !picturesOf(config->package, 640, 360) && !picturesOf(config->package, 360, 640)) {
		*width = 480;
		*height = 320;
		return true;
	}
	int w, h;
	bool turned = false, upright = false;
	return (!stated(config->package, &w, &h, &turned, &upright) && painted(config, width, height)) || known;
}

bool phoneSize(const struct PhoneConfig* config, int* width, int* height) {
	forgetTrials(0);
	sizing = true;
	picturesHold(true);   // (from one trial to the next)
	bool const known = sizeFound(config, width, height);
	endHelpers(*width, *height);
	sizing = false;
	picturesHold(false);
	forgetTrials(jarSum(config));
	return known;
}

// By the classes of its own a maker's phones had
// lg: whether there's anything in them like the soft keys' code only LG's phones had
// others: whether they tell the soft keys' codes most phones had from each other, and there's nothing like Motorola's
// pair: the maker whose two codes a class holds, when no other's are in any
static enum KeyLayout classMaker(const struct Package* package, bool* lg, bool* others, enum KeyLayout* pair) {
	static const struct { const char* name; enum KeyLayout layout; } makers[] = {
		{ "com/siemens/mp/", LAYOUT_SIEMENS }, { "com/motorola/", LAYOUT_MOTOROLA } };
	mz_zip_archive zip = { 0 };
	enum KeyLayout found = LAYOUT_COMMON;
	bool told = false, motorola = false, nokia = false, mixed = false, only[KEY_LAYOUTS] = { false };
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return found;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); i++) {
		static const uint8_t pushed[3] = { 0x11, 0xFF, 0x36 };   // (sipush -202)
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size > 1 << 20 || !strstr(about.m_filename, ".class")) {
			continue;
		}
		size_t const size = (size_t) about.m_uncomp_size;
		uint8_t* const d = malloc(size + 1);
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, size, 0)) {
			for (size_t at = 0; at + 3 <= size && !*lg; at++) {
				*lg = !memcmp(d + at, pushed, 3);
			}
			bool six = false, seven = false, positive = false, both[KEY_LAYOUTS][2] = { { false } };
			for (size_t at = 0; at + 2 <= size; at++) {
				// (As a case in a switch, or pushed. Motorola's -21 and -22 can be turned positive first, but 21 and 22 can
				// be anything in a class that doesn't read keys)
				int const code = at + 4 <= size && d[at] == 0xFF && d[at + 1] == 0xFF && d[at + 2] == 0xFF ? (int8_t) d[at + 3] :
					d[at] == 0x10 ? (int8_t) d[at + 1] : 0;
				six |= code == -6;
				seven |= code == -7;
				motorola |= code == -21 || code == -22;
				positive |= code == 21 || code == 22;
				both[LAYOUT_MOTOROLA][0] |= code == -21;
				both[LAYOUT_MOTOROLA][1] |= code == -22;
				// (Siemens' right soft key and fire: the left one's -1 is in most classes)
				both[LAYOUT_SIEMENS][0] |= code == -4;
				both[LAYOUT_SIEMENS][1] |= code == -26;
				int const wide = at + 4 <= size && d[at] == 0xFF && d[at + 1] == 0xFF && d[at + 2] == 0xFF ? d[at + 3] :
					at + 3 <= size && d[at] == 0x11 && d[at + 1] == 0xFF ? d[at + 2] : 0;
				both[LAYOUT_LG][0] |= wide == 0x36;   // (-202)
				both[LAYOUT_LG][1] |= wide == 0x35;   // (-203)
			}
			for (int l = 0; l < KEY_LAYOUTS; l++) {
				only[l] |= both[l][0] && both[l][1];
				// (A code of another's beside them, even one, and it's for more than one maker's)
				for (int other = 0; other < KEY_LAYOUTS && both[l][0] && both[l][1]; other++) {
					mixed |= six || seven || (other != l && other != LAYOUT_SIEMENS && (both[other][0] || both[other][1]));
				}
			}
			told |= six && seven;
			motorola |= six && seven && positive;
			static const char other[] = "com/nokia/mid/";
			for (size_t at = 0; at + sizeof(other) - 1 <= size && !nokia; at++) {
				nokia = d[at] == 'c' && !memcmp(d + at, other, sizeof(other) - 1);
			}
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
	// (With Nokia's as well they don't tell: it's asked for by name, or used only on a phone that has it)
	*others = told && !motorola;
	// Codes of one maker's only, and none of the common ones: they can't be for another's phones
	if (!nokia && !told && !mixed && only[LAYOUT_MOTOROLA] + only[LAYOUT_SIEMENS] + only[LAYOUT_LG] == 1) {
		*pair = only[LAYOUT_MOTOROLA] ? LAYOUT_MOTOROLA : only[LAYOUT_SIEMENS] ? LAYOUT_SIEMENS : LAYOUT_LG;
	}
	return nokia ? LAYOUT_COMMON : found;
}

enum { KEY_POINTS = 5, KEY_POINT = 180, KEY_FRAMES = 15 };

// The screen some frames after a key's pressed there, on a phone with these key codes: a number for it
static uint64_t answer(struct Phone* phone, const void* state, size_t size, enum KeyLayout layout, uint32_t key) {
	phoneLoad(phone, state, size);
	phone->state->layout = (int32_t) layout;
	for (int frame = 0; frame < KEY_FRAMES; frame++) {
		play(phone, &(struct PhoneInput) { .keys = frame < 6 ? key : 0 }, BUDGET);
	}
	uint64_t sum = 14695981039346656037u;
	for (int i = 0; i < phone->width * phone->height; i++) {
		sum = (sum ^ phone->state->screen[i]) * 1099511628211u;
	}
	return sum;
}

// Whose key codes a game was made for, by the classes it uses or else by which soft keys do something: it's tried on
// the screen in config, and now and then each maker's are pressed to see
static enum KeyLayout makerTried(const struct PhoneConfig* config, bool lg) {
	enum KeyLayout found = LAYOUT_COMMON;
	struct PhoneConfig trial = *config;
	trial.layout = LAYOUT_COMMON;
	trial.startMs = 1000000000000;
	trial.print = NULL;
	trial.log = NULL;
	char error[256];
	struct Phone* const phone = phoneOpen(&trial, error, sizeof(error));
	if (phone) {
		phone->mute = true;
	}
	size_t const size = phone ? vmStateSize(phone->vm) : 0;
	uint8_t* const state = phone ? malloc(size) : NULL;
	bool known = !state;
	for (int point = 0; point < KEY_POINTS && !known; point++) {
		for (int frame = 0; frame < KEY_POINT && !phone->vm->s->exited; frame++) {
			play(phone, &(struct PhoneInput) { 0 }, BUDGET);
		}
		if (phone->vm->s->exited) {
			break;
		}
		vmSave(phone->vm, state);
		uint64_t const still = answer(phone, state, size, LAYOUT_COMMON, 0);
		// (One maker's soft keys are another's arrows, so one that does something isn't enough by itself, unless no
		// other maker's keys do more)
		static const enum PhoneKey keys[3] = { KEY_SOFT_LEFT, KEY_SOFT_RIGHT, KEY_FIRE };
		static const enum KeyLayout order[KEY_LAYOUTS] = { LAYOUT_COMMON, LAYOUT_MOTOROLA, LAYOUT_LG, LAYOUT_SIEMENS };
		bool common = false;
		int most = 0;
		for (int l = 0; l < KEY_LAYOUTS && !known; l++) {
			if (order[l] == LAYOUT_LG && !lg) {
				continue;
			}
			uint64_t sums[3];
			bool did[3];
			for (int k = 0; k < 3; k++) {
				sums[k] = answer(phone, state, size, order[l], 1u << keys[k]);
				did[k] = sums[k] != still;
			}
			bool const soft = did[0] || did[1];
			int const all = did[0] + did[1] + did[2];
			if (order[l] == LAYOUT_COMMON) {
				common = soft;
				most = all;
				known = soft && all > 1;
			} else {
				known = soft && (all > most || (!common && order[l] != LAYOUT_SIEMENS)) && (did[2] || order[l] != LAYOUT_SIEMENS);
				// (Where LG's do something too, in a game that isn't for LG's, any key that it doesn't know does)
				known = known && (lg || answer(phone, state, size, LAYOUT_LG, 1u << KEY_SOFT_LEFT) == still);
				found = known ? order[l] : found;
				// (All three doing the same may only be a loading picture whose time they shift: it holds unless the
				// common ones turn out to do something later)
				if (known && !common && did[2] && sums[0] == sums[1] && sums[1] == sums[2]) {
					known = false;
					break;
				}
			}
		}
		if (common && !known) {
			known = true;
			found = LAYOUT_COMMON;
		}
		phoneLoad(phone, state, size);
	}
	free(state);
	phoneClose(phone);
	return found;
}

enum KeyLayout phoneMaker(const struct PhoneConfig* config) {
	bool lg = false, others = false;
	enum KeyLayout pair = LAYOUT_COMMON;
	enum KeyLayout const found = classMaker(config->package, &lg, &others, &pair);
	if (found != LAYOUT_COMMON || (others && !lg)) {
		return found;
	}
	if (!helping && !sizing && trialsOf != jarSum(config)) {
		forgetTrials(0);
	}
	bool mine;
	struct Tried* const t = tried(MAKER, LAYOUT_COMMON, config->width, config->height, 0, &mine);
	if (mine) {
		t->maker = makerTried(config, lg);
		endTrial(t);
	}
	enum KeyLayout const did = t->maker;
	if (!helping && !sizing) {   // (it's the last question)
		forgetTrials(0);
	}
	// (The numbers can be there for something else, so what the keys did counts for more)
	return did == LAYOUT_COMMON ? pair : did;
}

// What a phone takes for this at most, in MB: its heap, a second one where it goes back to what it was, and its program
static int taking(const struct Job* job) {
	int const heap = (int) (helpers.config.heapSize >> 20) << (job->width * job->height >= 320 * 480);
	return heap * (job->trial == MAKER ? 2 : 1) + heap / 4 + 8;
}

static void* helper(void* unused) {
	(void) unused;
	helping = true;
	for (;;) {
		pthread_mutex_lock(&trialsLock);
		while (!enough && (helpers.next == helpers.made || (helpers.taken && helpers.taken + taking(&helpers.jobs[helpers.next]) > MOST_TAKEN))) {
			pthread_cond_wait(&trialEnds, &trialsLock);
		}
		bool const over = enough;
		struct PhoneConfig config = helpers.config;
		struct Job const job = helpers.jobs[over ? 0 : helpers.next++];
		int const takes = taking(&job);
		helpers.taken += over ? 0 : takes;
		pthread_mutex_unlock(&trialsLock);
		if (over) {
			return NULL;
		}
		config.width = job.width;
		config.height = job.height;
		enum Words words;
		int colors, painted;
		bool ended;
		if (job.trial == MAKER) {
			phoneMaker(&config);
		} else if (job.trial == ASKS) {
			asks(&config, config.width, config.height);
		} else if (job.trial == DARK) {
			dark(&config, config.width, config.height, 0, &ended, NULL);
		} else {
			standsLate(&config, config.width, config.height, job.more, &words, &colors, &painted);
		}
		pthread_mutex_lock(&trialsLock);
		helpers.taken -= takes;
		pthread_cond_broadcast(&trialEnds);
		pthread_mutex_unlock(&trialsLock);
	}
}
