/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Numbers as text and back, and the trigonometry, worked out here so every host gives the same digits and bits.

#include "internal.h"

#include <math.h>

// --- Whole numbers of up to 5120 bits, the least significant word first

enum { WORDS = 160 };
struct Big { uint32_t w[WORDS]; int n; };

static void bigSet(struct Big* a, uint64_t v) {
	a->w[0] = (uint32_t) v;
	a->w[1] = (uint32_t) (v >> 32);
	a->n = a->w[1] ? 2 : a->w[0] ? 1 : 0;
}

static void bigTimes(struct Big* a, uint32_t by, uint32_t add) {
	uint64_t carry = add;
	for (int i = 0; i < a->n; i++) {
		carry += (uint64_t) a->w[i] * by;
		a->w[i] = (uint32_t) carry;
		carry >>= 32;
	}
	if (carry && a->n < WORDS) {
		a->w[a->n++] = (uint32_t) carry;
	}
}

static void bigTimesTen(struct Big* a, int power) {
	for (; power >= 9; power -= 9) {
		bigTimes(a, 1000000000, 0);
	}
	for (; power > 0; power--) {
		bigTimes(a, 10, 0);
	}
}

static void bigShift(struct Big* a, int bits) {
	int const words = bits / 32, rest = bits % 32;
	if (!a->n) {
		return;
	}
	int n = a->n + words + 1;
	n = n < WORDS ? n : WORDS;
	for (int i = n - 1; i >= 0; i--) {
		uint32_t const high = i - words >= 0 && i - words < a->n ? a->w[i - words] : 0;
		uint32_t const low = i - words - 1 >= 0 && i - words - 1 < a->n ? a->w[i - words - 1] : 0;
		a->w[i] = rest ? high << rest | low >> (32 - rest) : high;
	}
	while (n && !a->w[n - 1]) {
		n--;
	}
	a->n = n;
}

static int bigCompare(const struct Big* a, const struct Big* b) {
	if (a->n != b->n) {
		return a->n > b->n ? 1 : -1;
	}
	for (int i = a->n - 1; i >= 0; i--) {
		if (a->w[i] != b->w[i]) {
			return a->w[i] > b->w[i] ? 1 : -1;
		}
	}
	return 0;
}

static void bigAdd(struct Big* a, const struct Big* b) {
	uint64_t carry = 0;
	int const n = a->n > b->n ? a->n : b->n;
	for (int i = 0; i < n; i++) {
		carry += (uint64_t) (i < a->n ? a->w[i] : 0) + (i < b->n ? b->w[i] : 0);
		a->w[i] = (uint32_t) carry;
		carry >>= 32;
	}
	a->n = n;
	if (carry && n < WORDS) {
		a->w[a->n++] = (uint32_t) carry;
	}
}

static void bigTake(struct Big* a, const struct Big* b) {   // (b no larger than a)
	int64_t borrow = 0;
	for (int i = 0; i < a->n; i++) {
		borrow += (int64_t) a->w[i] - (i < b->n ? b->w[i] : 0);
		a->w[i] = (uint32_t) borrow;
		borrow >>= 32;
	}
	while (a->n && !a->w[a->n - 1]) {
		a->n--;
	}
}

// --- To text: the fewest digits that no other number is nearer to, as Java's toString has them

static int shortest(uint64_t mantissa, int exponent, bool lowEdge, char* digits, int* point) {
	// The number is r / s, and half the way to its neighbours up / s and down / s
	struct Big r, s, up, down, sum;
	bigSet(&r, mantissa);
	bigSet(&s, 1);
	bigSet(&up, 1);
	bigSet(&down, 1);
	if (exponent >= 0) {
		bigShift(&r, exponent + 1 + lowEdge);
		bigShift(&s, 1 + lowEdge);
		bigShift(&up, exponent + lowEdge);
		bigShift(&down, exponent);
	} else {
		bigShift(&r, 1 + lowEdge);
		bigShift(&s, -exponent + 1 + lowEdge);
		bigShift(&up, lowEdge);
	}
	bool const even = !(mantissa & 1);
	int k = 0;
	// Scaled so the first digit is the ones'
	for (;;) {
		sum = r;
		bigAdd(&sum, &up);
		int const c = bigCompare(&sum, &s);
		if (c > 0 || (c == 0 && even)) {
			bigTimes(&s, 10, 0);
			k++;
		} else {
			break;
		}
	}
	for (;;) {
		sum = r;
		bigAdd(&sum, &up);
		bigTimes(&sum, 10, 0);
		int const c = bigCompare(&sum, &s);
		if (c < 0 || (c == 0 && !even)) {
			bigTimes(&r, 10, 0);
			bigTimes(&up, 10, 0);
			bigTimes(&down, 10, 0);
			k--;
		} else {
			break;
		}
	}
	int n = 0;
	for (;;) {
		bigTimes(&r, 10, 0);
		bigTimes(&up, 10, 0);
		bigTimes(&down, 10, 0);
		int digit = 0;
		while (bigCompare(&r, &s) >= 0) {
			bigTake(&r, &s);
			digit++;
		}
		int const under = bigCompare(&r, &down);
		sum = r;
		bigAdd(&sum, &up);
		int const over = bigCompare(&sum, &s);
		bool const low = under < 0 || (under == 0 && even), high = over > 0 || (over == 0 && even);
		if ((low || high) && !n) {
			// Java has two digits where one would do: the nearest there are
			bigTimes(&r, 10, 0);
			int second = 0;
			while (bigCompare(&r, &s) >= 0) {
				bigTake(&r, &s);
				second++;
			}
			sum = r;
			bigAdd(&sum, &r);
			int const half = bigCompare(&sum, &s);
			int const both = digit * 10 + second + (half > 0 || (half == 0 && (second & 1)));
			if (both > 99) {
				digits[n++] = '1';
				k++;
				break;
			}
			digits[n++] = (char) ('0' + both / 10);
			if (both % 10) {
				digits[n++] = (char) ('0' + both % 10);
			}
			break;
		}
		if (low || high) {
			if (high) {
				sum = r;
				bigAdd(&sum, &r);
				int const half = bigCompare(&sum, &s);
				digit += !low || half > 0 || (half == 0 && (digit & 1));
			}
			digits[n++] = (char) ('0' + digit);
			break;
		}
		digits[n++] = (char) ('0' + digit);
	}
	*point = k;
	return n;
}

size_t formatDouble(double v, bool single, char* text) {
	char* p = text;
	if (v != v) {
		memcpy(text, "NaN", 4);
		return 3;
	}
	uint64_t mantissa;
	int exponent;
	bool negative, lowEdge;
	if (single) {
		uint32_t const bits = (uint32_t) floatSlot((float) v);
		negative = bits >> 31;
		exponent = (int) (bits >> 23 & 0xFF);
		mantissa = bits & 0x7FFFFF;
		lowEdge = !mantissa && exponent > 1;
		mantissa |= exponent ? 0x800000 : 0;
		exponent = exponent == 0xFF ? 0x7FFF : (exponent ? exponent : 1) - 150;
	} else {
		int64_t bits;
		memcpy(&bits, &v, 8);
		negative = bits < 0;
		exponent = (int) (bits >> 52 & 0x7FF);
		mantissa = (uint64_t) bits & 0xFFFFFFFFFFFFF;
		lowEdge = !mantissa && exponent > 1;
		mantissa |= exponent ? (uint64_t) 1 << 52 : 0;
		exponent = exponent == 0x7FF ? 0x7FFF : (exponent ? exponent : 1) - 1075;
	}
	if (negative) {
		*p++ = '-';
	}
	if (exponent == 0x7FFF) {
		memcpy(p, "Infinity", 9);
		return (size_t) (p - text) + 8;
	}
	if (!mantissa) {
		memcpy(p, "0.0", 4);
		return (size_t) (p - text) + 3;
	}
	char digits[24];
	int point;
	int const n = shortest(mantissa, exponent, lowEdge, digits, &point);
	// From a thousandth to ten million as it is, the rest as d.ddE±n
	bool const plain = point > -3 && point <= 7;
	int const whole = plain ? point : 1;
	if (whole <= 0) {
		*p++ = '0';
	}
	for (int i = 0; i < whole; i++) {
		*p++ = i < n ? digits[i] : '0';
	}
	*p++ = '.';
	for (int i = whole; i < 0; i++) {
		*p++ = '0';
	}
	int const from = whole > 0 ? whole : 0;
	for (int i = from; i < n; i++) {
		*p++ = digits[i];
	}
	if (from >= n) {
		*p++ = '0';
	}
	if (!plain) {
		int power = point - 1;
		*p++ = 'E';
		if (power < 0) {
			*p++ = '-';
			power = -power;
		}
		if (power >= 100) {
			*p++ = (char) ('0' + power / 100);
		}
		if (power >= 10) {
			*p++ = (char) ('0' + power / 10 % 10);
		}
		*p++ = (char) ('0' + power % 10);
	}
	*p = 0;
	return (size_t) (p - text);
}

// --- From text: the nearest number, the even one of two as near

bool parseDouble(const char* text, size_t length, bool single, double* v) {
	const char* p = text;
	const char* end = text + length;
	while (p < end && (uint8_t) *p <= ' ') {
		p++;
	}
	while (end > p && (uint8_t) end[-1] <= ' ') {
		end--;
	}
	bool const negative = p < end && *p == '-';
	p += p < end && (*p == '-' || *p == '+');
	struct Big top;
	bigSet(&top, 0);
	int power = 0, digits = 0;
	bool any = false, point = false, more = false;
	for (; p < end; p++) {
		if (*p == '.' && !point) {
			point = true;
		} else if (*p >= '0' && *p <= '9') {
			any = true;
			// (Past 800 digits only whether there's anything but zeros matters)
			if (digits < 800) {
				if (!top.n) {
					bigSet(&top, (uint64_t) (*p - '0'));
				} else {
					bigTimes(&top, 10, (uint32_t) (*p - '0'));
				}
				digits += top.n != 0;
				power -= point;
			} else {
				more |= *p != '0';
				power += !point;
			}
		} else {
			break;
		}
	}
	if (!any) {
		return false;
	}
	if (p < end && (*p == 'e' || *p == 'E')) {
		p++;
		bool const down = p < end && *p == '-';
		p += p < end && (*p == '-' || *p == '+');
		if (p >= end || *p < '0' || *p > '9') {
			return false;
		}
		int e = 0;
		for (; p < end && *p >= '0' && *p <= '9'; p++) {
			e = e < 100000 ? e * 10 + *p - '0' : e;
		}
		power += down ? -e : e;
	}
	if (p < end && strchr("fFdD", *p)) {
		p++;
	}
	if (p != end) {
		return false;
	}
	if (more) {
		bigTimes(&top, 10, 1);
		power--;
		digits++;
	}
	double result = 0;
	if (top.n && power + digits > 310) {
		result = INFINITY;
	} else if (top.n && power + digits > -330) {
		struct Big bottom;
		bigSet(&bottom, 1);
		if (power > 0) {
			bigTimesTen(&top, power);
		} else {
			bigTimesTen(&bottom, -power);
		}
		// Shifted so top / bottom has as many bits as a mantissa, or fewer for the numbers nearest to 0
		int const bits = single ? 24 : 53, least = single ? -149 : -1074;
		int size = (top.n * 32 - __builtin_clz(top.w[top.n - 1])) - (bottom.n * 32 - __builtin_clz(bottom.w[bottom.n - 1]));
		struct Big a = top, b = bottom;
		bigShift(size < 0 ? &a : &b, size < 0 ? -size : size);
		size += bigCompare(&a, &b) >= 0;
		int const shift = size - bits > least ? size - bits : least;
		bigShift(shift > 0 ? &bottom : &top, shift > 0 ? shift : -shift);
		uint64_t whole = 0;
		struct Big part = bottom;
		bigShift(&part, bits);
		for (int i = bits; i >= 0; i--) {   // (part is bottom shifted by i)
			whole <<= 1;
			if (bigCompare(&top, &part) >= 0) {
				bigTake(&top, &part);
				whole |= 1;
			}
			for (int w = 0; w < part.n; w++) {
				part.w[w] = part.w[w] >> 1 | (w + 1 < part.n ? part.w[w + 1] << 31 : 0);
			}
			while (part.n && !part.w[part.n - 1]) {
				part.n--;
			}
		}
		// What's left against half of the last bit
		bigShift(&top, 1);
		int const c = bigCompare(&top, &bottom);
		whole += c > 0 || (c == 0 && (whole & 1));
		result = ldexp((double) whole, shift);
	}
	if (single && result > 3.4028234663852886e38) {
		result = INFINITY;
	}
	*v = negative ? -result : result;
	return true;
}

// --- Sine, cosine and tangent: the angle less quarter turns, then their series

// The rest of x after n quarter turns, as two doubles; n's low two bits
static int quarters(double x, double* high, double* low) {
	// A quarter turn in parts of 33 bits, so n times one is exact, and what's after them
	static const double first = 0x1.921fb544p+0, second = 0x1.0b4611a6p-34, third = 0x1.3198a2e037073p-69;
	// (Past half a million, whole turns are taken off with a turn as near as a double has it, so the
	// result is less exact)
	x = fabs(x) > 0x1p19 ? fmod(x, 0x1.921fb54442d18p+2) : x;
	double const n = floor(x * 0x1.45f306dc9c883p-1 + 0.5);
	double const a = x - n * first, b = n * second, sum = a - b, lost = (a - sum) - b, c = n * third - lost;
	*high = sum - c;
	*low = (sum - *high) - c;
	return (int) ((int64_t) n & 3);
}

// Both for an angle up to an eighth of a turn, and the little that's added to it
static double sine(double x, double more) {
	double const z = x * x;
	double r = -1.0 / 121645100408832000.0;
	r = r * z + 1.0 / 355687428096000.0;
	r = r * z - 1.0 / 1307674368000.0;
	r = r * z + 1.0 / 6227020800.0;
	r = r * z - 1.0 / 39916800.0;
	r = r * z + 1.0 / 362880.0;
	r = r * z - 1.0 / 5040.0;
	r = r * z + 1.0 / 120.0;
	r = r * z - 1.0 / 6.0;
	return x + (r * z * x + more * (1 - z / 2));
}

static double cosine(double x, double more) {
	double const z = x * x;
	double r = 1.0 / 2432902008176640000.0;
	r = r * z - 1.0 / 6402373705728000.0;
	r = r * z + 1.0 / 20922789888000.0;
	r = r * z - 1.0 / 87178291200.0;
	r = r * z + 1.0 / 479001600.0;
	r = r * z - 1.0 / 3628800.0;
	r = r * z + 1.0 / 40320.0;
	r = r * z - 1.0 / 720.0;
	r = r * z + 1.0 / 24.0;
	double const half = z / 2, one = 1 - half;
	return one + ((1 - one) - half + (r * z * z - x * more));
}

double mathSin(double x) {
	if (!(fabs(x) <= 1.7976931348623157e308)) {
		return NAN;
	}
	if (fabs(x) < 0x1p-27) {
		return x;
	}
	double high, low;
	int const n = quarters(x, &high, &low);
	double const v = n & 1 ? cosine(high, low) : sine(high, low);
	return n & 2 ? -v : v;
}

double mathCos(double x) {
	if (!(fabs(x) <= 1.7976931348623157e308)) {
		return NAN;
	}
	double high, low;
	int const n = quarters(x, &high, &low);
	double const v = n & 1 ? sine(high, low) : cosine(high, low);
	return n == 1 || n == 2 ? -v : v;
}

double mathTan(double x) {
	if (!(fabs(x) <= 1.7976931348623157e308)) {
		return NAN;
	}
	if (fabs(x) < 0x1p-27) {
		return x;
	}
	double high, low;
	int const n = quarters(x, &high, &low);
	double const s = sine(high, low), c = cosine(high, low);
	return n & 1 ? -c / s : s / c;
}
