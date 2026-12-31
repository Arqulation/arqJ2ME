/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Text as it's drawn, from left to right, where that isn't as it's stored: Hebrew and Arabic run the other way,
// Arabic letters join, and one of Devanagari's vowels is written before the letters it's said after. This is what the
// Unicode Standard has (chapters 9 and 12, and annex 9's rules for a line without marks of its own for direction).
// Arabic that's stored in its joined shapes is in the order it's drawn in already: programs with their own way to
// write it, for phones that hadn't one, have it so.

#include "phone/phone.h"

#include <stdlib.h>

enum { NEITHER, LEFTWARD, RIGHTWARD, NUMBER, MARK };   // a character's direction: Hebrew's is leftward

struct Letter { uint16_t code; uint8_t way, level; };

// Arabic's joining letters: the code of the shape by itself, and how many there are after it's counted. With two it joins
// only the letter before it (the second), with four the one after it too (the third), or both (the fourth).
static const struct { uint16_t code, shape, shapes; } joining[] = {
	{ 0x621, 0xFE80, 1 }, { 0x622, 0xFE81, 2 }, { 0x623, 0xFE83, 2 }, { 0x624, 0xFE85, 2 }, { 0x625, 0xFE87, 2 }, { 0x626, 0xFE89, 4 },
	{ 0x627, 0xFE8D, 2 }, { 0x628, 0xFE8F, 4 }, { 0x629, 0xFE93, 2 }, { 0x62A, 0xFE95, 4 }, { 0x62B, 0xFE99, 4 }, { 0x62C, 0xFE9D, 4 },
	{ 0x62D, 0xFEA1, 4 }, { 0x62E, 0xFEA5, 4 }, { 0x62F, 0xFEA9, 2 }, { 0x630, 0xFEAB, 2 }, { 0x631, 0xFEAD, 2 }, { 0x632, 0xFEAF, 2 },
	{ 0x633, 0xFEB1, 4 }, { 0x634, 0xFEB5, 4 }, { 0x635, 0xFEB9, 4 }, { 0x636, 0xFEBD, 4 }, { 0x637, 0xFEC1, 4 }, { 0x638, 0xFEC5, 4 },
	{ 0x639, 0xFEC9, 4 }, { 0x63A, 0xFECD, 4 }, { 0x641, 0xFED1, 4 }, { 0x642, 0xFED5, 4 }, { 0x643, 0xFED9, 4 }, { 0x644, 0xFEDD, 4 },
	{ 0x645, 0xFEE1, 4 }, { 0x646, 0xFEE5, 4 }, { 0x647, 0xFEE9, 4 }, { 0x648, 0xFEED, 2 }, { 0x649, 0xFEEF, 2 }, { 0x64A, 0xFEF1, 4 },
	{ 0x671, 0xFB50, 2 }, { 0x679, 0xFB66, 4 }, { 0x67A, 0xFB5E, 4 }, { 0x67B, 0xFB52, 4 }, { 0x67E, 0xFB56, 4 }, { 0x67F, 0xFB62, 4 },
	{ 0x680, 0xFB5A, 4 }, { 0x683, 0xFB76, 4 }, { 0x684, 0xFB72, 4 }, { 0x686, 0xFB7A, 4 }, { 0x687, 0xFB7E, 4 }, { 0x688, 0xFB88, 2 },
	{ 0x68C, 0xFB84, 2 }, { 0x68D, 0xFB82, 2 }, { 0x68E, 0xFB86, 2 }, { 0x691, 0xFB8C, 2 }, { 0x698, 0xFB8A, 2 }, { 0x6A4, 0xFB6A, 4 },
	{ 0x6A6, 0xFB6E, 4 }, { 0x6A9, 0xFB8E, 4 }, { 0x6AD, 0xFBD3, 4 }, { 0x6AF, 0xFB92, 4 }, { 0x6B1, 0xFB9A, 4 }, { 0x6B3, 0xFB96, 4 },
	{ 0x6BA, 0xFB9E, 2 }, { 0x6BB, 0xFBA0, 4 }, { 0x6BE, 0xFBAA, 4 }, { 0x6C0, 0xFBA4, 2 }, { 0x6C1, 0xFBA6, 4 }, { 0x6C5, 0xFBE0, 2 },
	{ 0x6C6, 0xFBD9, 2 }, { 0x6C7, 0xFBD7, 2 }, { 0x6C8, 0xFBDB, 2 }, { 0x6C9, 0xFBE2, 2 }, { 0x6CB, 0xFBDE, 2 }, { 0x6CC, 0xFBFC, 4 },
	{ 0x6D0, 0xFBE4, 4 }, { 0x6D2, 0xFBAE, 2 }, { 0x6D3, 0xFBB0, 2 },
};
enum { STRETCH = 0x640, LAM = 0x644, JOINER = 0x200D, NON_JOINER = 0x200C, HALANT = 0x94D, NUKTA = 0x93C, VOWEL_I = 0x93F };

bool scriptMark(unsigned c) {
	return (c >= 0x591 && c <= 0x5C7 && c != 0x5BE && c != 0x5C0 && c != 0x5C3 && c != 0x5C6) || c == 0xFB1E || (c >= 0x610 && c <= 0x61A) ||
		(c >= 0x64B && c <= 0x65F) || c == 0x670 || (c >= 0x6D6 && c <= 0x6ED && c != 0x6DD && c != 0x6DE && c != 0x6E5 && c != 0x6E6 && c != 0x6E9);
}

static uint8_t wayOf(unsigned c) {
	if ((c >= '0' && c <= '9') || (c >= 0x660 && c <= 0x669) || (c >= 0x6F0 && c <= 0x6F9)) {
		return NUMBER;
	}
	if ((c >= 0x590 && c < 0x700) || (c >= 0xFB1D && c < 0xFB50)) {
		return scriptMark(c) ? MARK : LEFTWARD;
	}
	bool const letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == 0xAA || c == 0xB5 || c == 0xBA || (c >= 0xC0 && c != 0xD7 && c != 0xF7);
	return letter && !(c >= 0x2000 && c < 0x2C00) && !(c >= 0x3000 && c < 0x3004) ? RIGHTWARD : NEITHER;
}

static int joiningOf(unsigned c) {
	int low = 0, high = (int) (sizeof(joining) / sizeof(*joining));
	while (low < high) {
		int const middle = (low + high) / 2;
		if (joining[middle].code == c) {
			return middle;
		}
		if (joining[middle].code < c) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	return -1;
}

// Whether a letter joins the one after it, or the one before it
static bool joinsNext(unsigned c) {
	int const n = joiningOf(c);
	return c == STRETCH || c == JOINER || (n >= 0 && joining[n].shapes == 4);
}
static bool joinsPrevious(unsigned c) {
	int const n = joiningOf(c);
	return c == STRETCH || c == JOINER || (n >= 0 && joining[n].shapes > 1);
}

// The letters in the shapes they have side by side, how many are left
static uint32_t shape(const uint16_t* text, uint32_t count, struct Letter* to) {
	uint32_t made = 0;
	unsigned before = 0;   // the letter before this one, past any marks
	for (uint32_t i = 0; i < count; i++) {
		unsigned c = text[i];
		if (c == JOINER || c == NON_JOINER || c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E)) {
			before = c == JOINER || c == NON_JOINER ? c : before;
			continue;
		}
		uint8_t const way = wayOf(c);
		int const n = joiningOf(c);
		if (n >= 0) {
			uint32_t next = i + 1;
			while (next < count && scriptMark(text[next])) {
				next++;
			}
			bool const joined = joinsNext(before) && joining[n].shapes > 1;
			before = c;
			unsigned const after = next < count ? text[next] : 0;
			if (c == LAM && next == i + 1 && (after == 0x622 || after == 0x623 || after == 0x625 || after == 0x627)) {
				// (These two are one letter)
				c = (after == 0x622 ? 0xFEF5 : after == 0x623 ? 0xFEF7 : after == 0x625 ? 0xFEF9 : 0xFEFB) + joined;
				before = after;
				i++;
			} else {
				c = joining[n].shape + joined + (joining[n].shapes == 4 && joinsPrevious(after) ? 2u : 0u);
			}
		} else if (way != MARK) {
			before = c;
		}
		to[made++] = (struct Letter) { .code = (uint16_t) c, .way = way };
		if (c == VOWEL_I) {
			uint32_t at = made - 1;
			while (at > 0) {
				at -= at > 1 && to[at - 1].code == NUKTA ? 2 : 1;
				if (at < 2 || to[at - 1].code != HALANT) {
					break;
				}
				at--;
			}
			struct Letter const vowel = to[made - 1];
			memmove(to + at + 1, to + at, (made - 1 - at) * sizeof(*to));
			to[at] = vowel;
		}
	}
	return made;
}

static unsigned mirrored(unsigned c) {
	static const char pairs[] = "()[]<>{}";
	const char* const at = c < 128 && c ? strchr(pairs, (int) c) : NULL;
	return at ? (unsigned char) pairs[(at - pairs) ^ 1] : c == 0xAB ? 0xBB : c == 0xBB ? 0xAB : c;
}

static void reverse(struct Letter* p, uint32_t count) {
	for (uint32_t a = 0, b = count; a + 1 < b; a++) {
		struct Letter const t = p[a];
		p[a] = p[--b];
		p[b] = t;
	}
}

static void order(struct Letter* p, uint32_t count) {
	uint8_t base = RIGHTWARD;
	for (uint32_t i = 0; i < count; i++) {
		if (p[i].way == LEFTWARD || p[i].way == RIGHTWARD) {
			base = p[i].way;
			break;
		}
	}
	// What's part of a number, then which way it goes: a number's own way is rightward, but among leftward letters it's one of them
	for (uint32_t i = 1; i + 1 < count; i++) {
		bool const inside = p[i].code && p[i].code < 128 && strchr(".,:/+-", p[i].code);
		if (inside && p[i - 1].way == NUMBER && p[i + 1].way == NUMBER) {
			p[i].way = NUMBER;
		}
	}
	for (uint32_t i = 0; i < count; i++) {
		if ((p[i].code == '%' || p[i].code == '$' || p[i].code == 0x66A) && ((i && p[i - 1].way == NUMBER) || (i + 1 < count && p[i + 1].way == NUMBER))) {
			p[i].way = NUMBER;
		}
	}
	uint8_t strong = base;
	for (uint32_t i = 0; i < count; i++) {
		if (p[i].way == MARK) {
			p[i].way = i ? p[i - 1].way : base;
			p[i].level = i ? p[i - 1].level : base == LEFTWARD;
			continue;
		}
		if (p[i].way == LEFTWARD || p[i].way == RIGHTWARD) {
			strong = p[i].way;
		}
		p[i].level = p[i].way == LEFTWARD ? 1 : p[i].way == NUMBER && strong == LEFTWARD ? 2 : base == LEFTWARD ? 2 : 0;
	}
	for (uint32_t i = 0; i < count;) {
		if (p[i].way != NEITHER) {
			i++;
			continue;
		}
		uint32_t end = i;
		while (end < count && p[end].way == NEITHER) {
			end++;
		}
		// (Between two that go the same way they go with them, and else with the line)
		bool const left = i ? p[i - 1].level == 1 || (p[i - 1].way == NUMBER && p[i - 1].level == 2) : base == LEFTWARD;
		bool const right = end < count ? p[end].level == 1 || (p[end].way == NUMBER && p[end].level == 2) : base == LEFTWARD;
		for (bool const leftward = left == right ? left : base == LEFTWARD; i < end; i++) {
			p[i].level = leftward ? 1 : base == LEFTWARD ? 2 : 0;
		}
	}
	for (int level = 2; level > 0; level--) {
		for (uint32_t i = 0; i < count; i++) {
			uint32_t end = i;
			while (end < count && p[end].level >= level) {
				end++;
			}
			if (end > i) {
				reverse(p + i, end - i);
				i = end;
			}
		}
	}
	// A letter's marks stay after it
	for (uint32_t i = 0; i < count; i++) {
		uint32_t end = i;
		while (end < count && p[end].level == 1 && scriptMark(p[end].code)) {
			end++;
		}
		if (end > i) {
			reverse(p + i, end < count && p[end].level == 1 ? end - i + 1 : end - i);
			i = end;
		}
	}
	for (uint32_t i = 0; i < count; i++) {
		if (p[i].level == 1) {
			p[i].code = (uint16_t) mirrored(p[i].code);
		}
	}
}

uint16_t* scriptText(const uint16_t* text, uint32_t* count) {
	bool leftward = false, needed = false;
	for (uint32_t i = 0; i < *count; i++) {
		unsigned const c = text[i];
		bool const other = (c >= 0x590 && c < 0x700) || (c >= 0xFB1D && c < 0xFB50);
		leftward |= other;
		needed |= other || c == VOWEL_I;
	}
	struct Letter* const placed = needed ? malloc(*count * sizeof(*placed)) : NULL;
	if (!placed) {
		return NULL;
	}
	uint32_t const made = shape(text, *count, placed);
	if (leftward) {
		order(placed, made);
	}
	// (In place: what's written is never past what's still to be read)
	uint16_t* const codes = (uint16_t*) placed;
	for (uint32_t i = 0; i < made; i++) {
		uint16_t const code = placed[i].code;
		memcpy(codes + i, &code, sizeof(code));
	}
	*count = made;
	return codes;
}
