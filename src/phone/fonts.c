/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The phone's letters, drawn from the font the app has too (Inter, under the SIL Open Font License) at the sizes a
// phone with this screen would have. Each is drawn once, when it's first needed. What a letter looks like depends
// on nothing else, so they aren't in save states.

#include "phone/phone.h"

#include <math.h>
#include <stdlib.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include "phone-fonts.inc"

enum { STYLE_BOLD = 1, STYLE_ITALIC = 2, SIZE_SMALL = 8, SIZE_LARGE = 16, FACE_MONOSPACE = 32 };

struct Face {
	int height, baseline, digit;   // digit: the widest one, for the monospaced
	float scale;
	const stbtt_fontinfo* font;
	bool slanted, even;
	struct Glyph* pages[256];      // of 256 letters each, made when one's needed
	bool* made[256];
};

struct Fonts {
	stbtt_fontinfo plain, bold;
	int sizes[3];
	struct Face faces[3 * 2 * 2 * 2];
	struct Glyph none;
};

// The heights of a line: small, medium and large, on a screen this wide
static void chooseSizes(int width, int height, int* sizes) {
	static const struct { int least, sizes[3]; } table[] = {
		{ 0, { 9, 10, 12 } }, { 120, { 11, 13, 15 } }, { 170, { 13, 15, 18 } }, { 230, { 16, 19, 23 } }, { 310, { 20, 24, 29 } }, { 470, { 26, 32, 38 } },
	};
	int const side = width < height ? width : height;
	for (size_t i = 0; i < sizeof(table) / sizeof(*table); i++) {
		if (side >= table[i].least) {
			memcpy(sizes, table[i].sizes, sizeof(table[i].sizes));
		}
	}
}

struct Fonts* fontsOpen(int width, int height) {
	struct Fonts* const f = calloc(1, sizeof(*f));
	if (!f || !stbtt_InitFont(&f->plain, fontInterMedium, 0) || !stbtt_InitFont(&f->bold, fontInterSemiBold, 0)) {
		free(f);
		return NULL;
	}
	chooseSizes(width, height, f->sizes);
	return f;
}

void fontsClose(struct Fonts* f) {
	for (size_t i = 0; f && i < sizeof(f->faces) / sizeof(*f->faces); i++) {
		for (int page = 0; page < 256; page++) {
			for (int n = 0; f->faces[i].pages[page] && n < 256; n++) {
				free((void*) f->faces[i].pages[page][n].alpha);
			}
			free(f->faces[i].pages[page]);
			free(f->faces[i].made[page]);
		}
	}
	free(f);
}

static int advanceOf(const struct Face* face, unsigned code) {
	int advance, bearing;
	stbtt_GetCodepointHMetrics(face->font, (int) code, &advance, &bearing);
	return (int) floorf((float) advance * face->scale + 0.5f);
}

static struct Face* faceOf(struct Fonts* f, int font) {
	int const size = font & SIZE_LARGE ? 2 : font & SIZE_SMALL ? 0 : 1;
	int const n = size + 3 * ((font & STYLE_BOLD ? 1 : 0) + (font & STYLE_ITALIC ? 2 : 0) + (font & FACE_MONOSPACE ? 4 : 0));
	struct Face* const face = &f->faces[n];
	if (!face->font) {
		face->font = font & STYLE_BOLD ? &f->bold : &f->plain;
		face->height = f->sizes[size];
		face->scale = stbtt_ScaleForPixelHeight(face->font, (float) face->height);
		int ascent, descent, gap;
		stbtt_GetFontVMetrics(face->font, &ascent, &descent, &gap);
		face->baseline = (int) floorf((float) ascent * face->scale + 0.5f);
		face->slanted = font & STYLE_ITALIC;
		face->even = font & FACE_MONOSPACE;
		for (unsigned c = '0'; c <= '9'; c++) {
			int const wide = advanceOf(face, c);
			face->digit = wide > face->digit ? wide : face->digit;
		}
	}
	return face;
}

static void draw(const struct Face* face, unsigned code, struct Glyph* g) {
	g->advance = (int16_t) ((code && code < ' ') || (code >= 0x7F && code < 0xA0) ? 0 : advanceOf(face, code));
	if (!g->advance) {
		return;
	}
	int w = 0, h = 0, x = 0, y = 0;
	uint8_t* const made = stbtt_GetCodepointBitmap(face->font, face->scale, face->scale, (int) code, &w, &h, &x, &y);
	if (made) {
		// (A slant leans the rows above the baseline a quarter of their height)
		int const lean = face->slanted ? (-y + 3) / 4 : 0, wide = w + lean;
		uint8_t* const alpha = calloc(1, (size_t) wide * (size_t) h + 1);
		for (int row = 0; alpha && row < h; row++) {
			int const by = lean ? (-(y + row) + 3) / 4 : 0;
			for (int i = 0; i < w; i++) {
				// A little heavier than drawn: thin strokes at these sizes would be faint
				int const a = made[row * w + i] * 5 / 4, at = i + (by > 0 ? by : 0);
				if (at < wide) {
					alpha[row * wide + at] = (uint8_t) (a > 255 ? 255 : a);
				}
			}
		}
		stbtt_FreeBitmap(made, NULL);
		if (alpha) {
			g->alpha = alpha;
			g->w = (int16_t) wide;
			g->h = (int16_t) h;
			g->x = (int16_t) x;
			g->y = (int16_t) y;
		}
	}
	if (face->even) {
		g->x = (int16_t) (g->x + (face->digit - g->advance) / 2);
		g->advance = (int16_t) face->digit;
	}
}

const struct Glyph* fontGlyph(struct Fonts* f, int font, unsigned code) {
	struct Face* const face = faceOf(f, font);
	unsigned const page = code >> 8 & 255, n = code & 255;
	if (!face->pages[page]) {
		face->pages[page] = calloc(256, sizeof(*face->pages[page]));
		face->made[page] = calloc(256, sizeof(*face->made[page]));
	}
	if (!face->pages[page] || !face->made[page]) {
		return &f->none;
	}
	if (!face->made[page][n]) {
		face->made[page][n] = true;
		draw(face, code, &face->pages[page][n]);
	}
	return &face->pages[page][n];
}

int fontHeight(struct Fonts* f, int font) { return faceOf(f, font)->height; }
int fontBaseline(struct Fonts* f, int font) { return faceOf(f, font)->baseline; }
