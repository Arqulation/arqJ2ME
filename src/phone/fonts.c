/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The phone's letters, drawn from the font the app has too (Inter, under the SIL Open Font License) at the sizes a
// phone with this screen would have. Each is drawn once, when it's first needed. What a letter looks like depends
// on nothing else, so they aren't in save states. The Chinese, Japanese and Korean ones are from letters.bin (made from
// Noto Sans CJK, under the same license, by tools/mkletters.py), and the Hebrew, Arabic, Thai and Devanagari ones from
// scripts.ttf (made from Noto Sans's by tools/mkscripts.py).

#include "phone/phone.h"

#include <math.h>
#include <stdlib.h>

#include <miniz.h>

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
enum { DOTS = 24, LETTER = DOTS * DOTS / 8 };   // letters.bin's pictures: their side, and the bytes of one

struct Face {
	int height, baseline, digit;   // digit: the widest one, for the monospaced
	int square;                    // the side of a Chinese letter
	float scale;
	const stbtt_fontinfo* font;
	bool slanted, even, bold;
	struct Glyph* pages[256];      // of 256 letters each, made when one's needed
	bool* made[256];
};

struct Fonts {
	stbtt_fontinfo plain, bold, scripts;
	int sizes[3];
	struct Face faces[3 * 2 * 2 * 2];
	struct Glyph none;
	uint8_t* letters;   // letters.bin unpacked, when the first of them is needed
	unsigned letterCount;
	bool lettersTried;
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
	if (!f || !stbtt_InitFont(&f->plain, fontInterMedium, 0) || !stbtt_InitFont(&f->bold, fontInterSemiBold, 0) ||
		!stbtt_InitFont(&f->scripts, fontscripts, 0)) {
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
	if (f) {
		free(f->letters);
	}
	free(f);
}

static int advanceIn(const stbtt_fontinfo* font, float scale, unsigned code) {
	int advance, bearing;
	stbtt_GetCodepointHMetrics(font, (int) code, &advance, &bearing);
	return (int) floorf((float) advance * scale + 0.5f);
}
static int advanceOf(const struct Face* face, unsigned code) { return advanceIn(face->font, face->scale, code); }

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
		face->square = (face->height * 9 + 5) / 10;
		face->bold = font & STYLE_BOLD;
		face->slanted = font & STYLE_ITALIC;
		face->even = font & FACE_MONOSPACE;
		for (unsigned c = '0'; c <= '9'; c++) {
			int const wide = advanceOf(face, c);
			face->digit = wide > face->digit ? wide : face->digit;
		}
	}
	return face;
}

// A letter's rows in letters.bin, NULL for one it hasn't
static const uint8_t* letterOf(struct Fonts* f, unsigned code) {
	if (!f->lettersTried) {
		f->lettersTried = true;
		unsigned const count = fontletters[0] | (unsigned) fontletters[1] << 8;
		size_t const size = (size_t) count * (2 + LETTER);
		f->letters = malloc(size);
		if (f->letters && tinfl_decompress_mem_to_mem(f->letters, size, fontletters + 4, sizeof(fontletters) - 4, 0) == size) {
			f->letterCount = count;
		}
	}
	unsigned low = 0, high = f->letterCount;
	while (low < high) {
		unsigned const middle = (low + high) / 2, at = (unsigned) f->letters[middle * 2] << 8 | f->letters[middle * 2 + 1];
		if (at == code) {
			return f->letters + (size_t) f->letterCount * 2 + (size_t) middle * LETTER;
		}
		if (at < code) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return NULL;
}

// One of them at a face's size: each dot is as dark as the part of it that's covered
static uint8_t* drawLetter(const struct Face* face, const uint8_t* rows) {
	int const side = face->square;
	uint8_t* const made = malloc((size_t) side * (size_t) side);
	uint32_t dots[DOTS], above = 0;
	for (int y = 0; y < DOTS; y++) {
		above ^= (uint32_t) rows[y * 3] << 16 | (uint32_t) rows[y * 3 + 1] << 8 | rows[y * 3 + 2];
		dots[y] = face->bold ? above | above >> 1 : above;
	}
	// (In parts of 1 / (DOTS * side) of the letter's side, both kinds of dot are whole numbers)
	for (int y = 0; made && y < side; y++) {
		for (int x = 0; x < side; x++) {
			int covered = 0;
			for (int v = y * DOTS / side; v < DOTS && v * side < (y + 1) * DOTS; v++) {
				int const top = v * side > y * DOTS ? v * side : y * DOTS;
				int const bottom = (v + 1) * side < (y + 1) * DOTS ? (v + 1) * side : (y + 1) * DOTS;
				for (int u = x * DOTS / side; u < DOTS && u * side < (x + 1) * DOTS; u++) {
					if (dots[v] >> (DOTS - 1 - u) & 1) {
						int const left = u * side > x * DOTS ? u * side : x * DOTS;
						int const right = (u + 1) * side < (x + 1) * DOTS ? (u + 1) * side : (x + 1) * DOTS;
						covered += (right - left) * (bottom - top);
					}
				}
			}
			made[y * side + x] = (uint8_t) (covered * 255 / (DOTS * DOTS));
		}
	}
	return made;
}

static void draw(struct Fonts* f, const struct Face* face, unsigned code, struct Glyph* g) {
	bool const own = code < 0x590 || stbtt_FindGlyphIndex(face->font, (int) code), script = !own && stbtt_FindGlyphIndex(&f->scripts, (int) code);
	const uint8_t* const letter = !own && !script ? letterOf(f, code) : NULL;
	// (As large as the other letters: so many dots to an em)
	float const scale = script ? stbtt_ScaleForMappingEmToPixels(&f->scripts, face->scale / stbtt_ScaleForMappingEmToPixels(face->font, 1)) : face->scale;
	g->advance = (int16_t) (letter ? face->square : (code && code < ' ') || (code >= 0x7F && code < 0xA0) ? 0 : advanceIn(script ? &f->scripts : face->font, scale, code));
	if (!g->advance && !script) {
		return;
	}
	g->over = script && scriptMark(code);
	int w = 0, h = 0, x = 0, y = 0;
	uint8_t* made;
	if (letter) {
		made = drawLetter(face, letter);
		w = h = face->square;
		y = -(face->square * 88 + 50) / 100;
	} else {
		made = stbtt_GetCodepointBitmap(script ? &f->scripts : face->font, scale, scale, (int) code, &w, &h, &x, &y);
	}
	if (made) {
		// (A slant leans the rows above the baseline a quarter of their height)
		int const lean = face->slanted ? (-y + 3) / 4 : 0, thick = script && face->bold, wide = w + lean + thick;
		uint8_t* const alpha = calloc(1, (size_t) wide * (size_t) h + 1);
		for (int row = 0; alpha && row < h; row++) {
			int const by = lean ? (-(y + row) + 3) / 4 : 0;
			for (int i = 0; i < w; i++) {
				// A little heavier than drawn: thin strokes at these sizes would be faint
				int const a = made[row * w + i] * 5 / 4, at = i + (by > 0 ? by : 0);
				for (int k = at; k <= at + thick && k < wide; k++) {   // (There's one weight of the other scripts)
					alpha[row * wide + k] = (uint8_t) (a > 255 ? 255 : a > alpha[row * wide + k] ? a : alpha[row * wide + k]);
				}
			}
		}
		free(made);
		if (alpha) {
			g->alpha = alpha;
			g->w = (int16_t) wide;
			g->h = (int16_t) h;
			g->x = (int16_t) x;
			g->y = (int16_t) y;
		}
	}
	if (face->even && !letter && !script) {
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
		draw(f, face, code, &face->pages[page][n]);
	}
	return &face->pages[page][n];
}

int fontHeight(struct Fonts* f, int font) { return faceOf(f, font)->height; }
int fontBaseline(struct Fonts* f, int font) { return faceOf(f, font)->baseline; }
