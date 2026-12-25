/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The AMR narrowband decoder, from its description in 3GPP TS 26.090, clause 6. (The equations' numbers are that
// document's.) It's worked out in doubles with nothing from the host's math library but sqrt, so that it comes out
// the same everywhere. Comfort noise (SID) and lost frames are silence: sound files for phones hold neither.

#include "phone/amr.h"

#include "vm/internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "phone/amr-tables.inc"

enum { M475, M515, M590, M670, M740, M795, M102, M122 };
enum { PAST = 154, SUB = 40 };

static const uint8_t frameBits[8] = { 95, 103, 118, 134, 148, 159, 204, 244 };

// 2^x, and the base 2 logarithm
static double exp2_(double x) {
	x = x < -60 ? -60 : x > 60 ? 60 : x;
	int const whole = (int) x - (x < 0);
	double const y = (x - whole) * 0.693147180559945309;
	double sum = 1;
	for (int i = 16; i; i--) {
		sum = 1 + sum * y / i;
	}
	return whole < 0 ? sum / (double) (1ull << -whole) : sum * (double) (1ull << whole);
}

static double log2_(double x) {
	int whole = 0;
	for (; x >= 1.5; x /= 2) {
		whole++;
	}
	for (; x < 0.75; x *= 2) {
		whole--;
	}
	double const y = (x - 1) / (x + 1);
	double sum = 0;
	for (int i = 25; i > 0; i -= 2) {
		sum = sum * y * y + 1.0 / i;
	}
	return whole + 2 * y * sum * 1.44269504088896341;
}

static double decibels(double factor) { return 6.02059991327962390 * log2_(factor); }

static double within(double v, double least, double most) { return v < least ? least : v > most ? most : v; }

static int take(const uint8_t** bits, int count) {
	int v = 0;
	while (count--) {
		v = v << 1 | *(*bits)++;
	}
	return v;
}

// --- The filter: line spectral frequencies (16384 is 4 kHz) to pairs, and to A(z)'s coefficients (clause 5.2.4)

static void pairsOf(double* frequencies, double* pairs) {
	double least = 205;     // (50 Hz apart, and in order)
	for (int i = 0; i < 10; i++) {
		frequencies[i] = frequencies[i] < least ? least : frequencies[i];
		least = frequencies[i] + 205;
		pairs[i] = mathCos(frequencies[i] * (3.14159265358979324 / 16384));
	}
}

static void filterOf(const double* pairs, double* a) {
	double f[2][6];
	for (int k = 0; k < 2; k++) {
		f[k][0] = 1;
		f[k][1] = -2 * pairs[k];
		for (int i = 2; i <= 5; i++) {
			double const b = -2 * pairs[2 * i - 2 + k];
			f[k][i] = b * f[k][i - 1] + 2 * f[k][i - 2];
			for (int j = i - 1; j > 1; j--) {
				f[k][j] += b * f[k][j - 1] + f[k][j - 2];
			}
			f[k][1] += b;
		}
	}
	for (int i = 5; i > 0; i--) {
		f[0][i] += f[0][i - 1];
		f[1][i] -= f[1][i - 1];
	}
	a[0] = 1;
	for (int i = 1; i <= 5; i++) {
		a[i] = (f[0][i] + f[1][i]) / 2;
		a[11 - i] = (f[0][i] - f[1][i]) / 2;
	}
}

// The four subframes' pairs
static void readLines(struct AmrDecoder* d, int mode, const uint8_t** bits, double pairs[4][10]) {
	double f[10];
	if (mode == M122) {
		static const int16_t* const books[5] = { matrix1, matrix2, matrix3, matrix4, matrix5 };
		static const uint8_t widths[5] = { 7, 8, 9, 8, 6 };
		double left[2][10];
		for (int i = 0; i < 5; i++) {
			int at = take(bits, widths[i]), sign = 1;
			if (i == 2) {
				sign = at & 1 ? -1 : 1;
				at >>= 1;
			}
			for (int k = 0; k < 4; k++) {
				left[k >> 1][2 * i + (k & 1)] = sign * books[i][4 * at + k];
			}
		}
		for (int v = 0; v < 2; v++) {
			for (int i = 0; i < 10; i++) {
				f[i] = mean5[i] + 0.65 * d->residual[i] + left[v][i];
			}
			pairsOf(f, pairs[2 * v + 1]);
		}
		memcpy(d->residual, left[1], sizeof(d->residual));
		for (int i = 0; i < 10; i++) {
			pairs[0][i] = (d->lines[i] + pairs[1][i]) / 2;
			pairs[2][i] = (pairs[1][i] + pairs[3][i]) / 2;
		}
	} else {
		bool const low = mode <= M515;
		int const one = take(bits, mode == M795 ? 9 : 8), two = take(bits, low ? 8 : 9), three = take(bits, low ? 7 : 9);
		double left[10];
		for (int i = 0; i < 3; i++) {
			left[i] = (mode == M795 ? split1of795 : split1)[3 * one + i];
			left[3 + i] = split2[3 * (low ? 2 * two : two) + i];
		}
		for (int i = 0; i < 4; i++) {
			left[6 + i] = (low ? split3low : split3)[4 * three + i];
		}
		for (int i = 0; i < 10; i++) {
			f[i] = mean3[i] + foretell3[i] / 32768.0 * d->residual[i] + left[i];
		}
		memcpy(d->residual, left, sizeof(left));
		pairsOf(f, pairs[3]);
		for (int k = 0; k < 3; k++) {
			for (int i = 0; i < 10; i++) {
				pairs[k][i] = ((3 - k) * d->lines[i] + (k + 1) * pairs[3][i]) / 4;
			}
		}
	}
	memcpy(d->lines, pairs[3], sizeof(d->lines));
}

// --- The adaptive codebook: the excitation of a pitch lag ago (clause 5.6)

// The lag and its sixths
static int readLag(struct AmrDecoder* d, int mode, int sub, const uint8_t** bits, int* sixths) {
	bool const whole = sub == 0 || (sub == 2 && mode > M515);
	int lag, part;
	if (mode == M122) {
		int const v = take(bits, whole ? 9 : 6);
		if (whole) {
			lag = v < 463 ? (v + 5) / 6 + 17 : v - 368;
			part = v < 463 ? v - 6 * lag + 105 : 0;
		} else {
			int const least = (int) within(d->lag - 5, 18, 134), step = (v + 5) / 6 - 1;
			lag = least + step;
			part = v - 6 * step - 3;
		}
	} else if (whole) {
		int const v = take(bits, 8);
		lag = v < 197 ? (v + 2) / 3 + 19 : v - 112;
		part = v < 197 ? 2 * (v - 3 * lag + 58) : 0;
	} else if (mode >= M740) {
		int const v = take(bits, mode == M795 ? 6 : 5), step = (v + 2) / 3 - 1;
		lag = (mode == M795 ? (int) within(d->lag - 10, 20, 124) : (int) within(d->lag - 5, 20, 134)) + step;
		part = 2 * (v - 2 - 3 * step);
	} else {
		int const v = take(bits, 4), least = (int) within(d->lag - 5, 20, 134);
		if (v < 4 || v > 11) {
			lag = least + (v < 4 ? v : v - 6);
			part = 0;
		} else {
			int const thirds = v - 4 - 5 + 6;   // from two below the middle
			lag = least + 3 + (thirds + 1) / 3;
			part = 2 * (thirds - 3 * ((thirds + 1) / 3));
		}
	}
	lag = lag < 17 ? 17 : lag > 143 ? 143 : lag;
	d->lag = lag;
	*sixths = part;
	return lag;
}

// (40), with the filter b60: a sinc that cuts off at 3.6 kHz in a Hamming window
static void oldExcitation(double* u, int lag, int sixths, double* v) {
	static double filter[61];
	if (!filter[0]) {
		double sum = 0;
		for (int i = 60; i >= 0; i--) {
			double const x = i * (0.15 * 3.14159265358979324);
			double const h = i == 60 ? 0 : (i ? mathSin(x) / x : 1) * (0.54 + 0.46 * mathCos(i * (3.14159265358979324 / 60)));
			filter[i] = h;
			sum += i ? 2 * h : h;
		}
		for (int i = 60; i >= 0; i--) {
			filter[i] *= 6 / sum;
		}
	}
	int const t = sixths > 0 ? 6 - sixths : -sixths, k = lag + (sixths > 0);
	for (int n = 0; n < SUB; n++) {
		double sum = 0;
		for (int i = 0; i < 10; i++) {
			sum += u[n - k - i] * filter[t + 6 * i] + u[n - k + 1 + i] * filter[6 - t + 6 * i];
		}
		v[n] = u[n] = sum;      // (a lag shorter than the subframe takes from what's just been made)
	}
}

// --- The algebraic codebook: a few pulses (clause 5.7)

static const uint8_t ungray[8] = { 0, 1, 3, 2, 5, 6, 4, 7 };

static void readCode(int mode, int sub, const uint8_t** bits, double* c) {
	memset(c, 0, SUB * sizeof(*c));
	if (mode == M122) {
		int first[5], sign[5];
		for (int i = 0; i < 5; i++) {
			sign[i] = take(bits, 1) ? -1 : 1;
			first[i] = 5 * ungray[take(bits, 3)] + i;
			c[first[i]] += sign[i];
		}
		for (int i = 0; i < 5; i++) {
			int const at = 5 * ungray[take(bits, 3)] + i;
			c[at] += at < first[i] ? -sign[i] : sign[i];
		}
	} else if (mode == M102) {
		int sign[4], at[8];
		for (int i = 0; i < 4; i++) {
			sign[i] = take(bits, 1) ? -1 : 1;
		}
		static const uint8_t groups[2][3] = { { 0, 4, 1 }, { 2, 6, 5 } };
		for (int g = 0; g < 2; g++) {
			int const v = take(bits, 10), high = v >> 3 > 124 ? 124 : v >> 3;
			at[groups[g][0]] = high % 5 * 2 + (v & 1);
			at[groups[g][1]] = high / 5 % 5 * 2 + (v >> 1 & 1);
			at[groups[g][2]] = high / 25 * 2 + (v >> 2 & 1);
		}
		int const v = take(bits, 7), high = ((v >> 2) * 25 + 12) >> 5, row = high / 5;
		at[3] = (row & 1 ? 4 - high % 5 : high % 5) * 2 + (v & 1);
		at[7] = row * 2 + (v >> 1 & 1);
		for (int i = 0; i < 4; i++) {
			int const a = 4 * at[i] + i, b = 4 * at[i + 4] + i;
			c[a] += sign[i];
			c[b] += b < a ? -sign[i] : sign[i];
		}
	} else {
		int at[4], pulses;
		if (mode >= M740) {
			int const v = take(bits, 13);
			for (int i = 0; i < 3; i++) {
				at[i] = 5 * ungray[v >> 3 * i & 7] + i;
			}
			at[3] = 5 * ungray[v >> 10] + 3 + (v >> 9 & 1);
			pulses = 4;
		} else if (mode == M670) {
			int const v = take(bits, 11);
			at[0] = 5 * (v & 7);
			at[1] = 5 * (v >> 4 & 7) + 1 + 2 * (v >> 3 & 1);
			at[2] = 5 * (v >> 8) + 2 + 2 * (v >> 7 & 1);
			pulses = 3;
		} else if (mode == M590) {
			static const uint8_t lanes[4] = { 0, 1, 2, 4 };
			int const v = take(bits, 9);
			at[0] = 5 * (v >> 1 & 7) + 1 + 2 * (v & 1);
			at[1] = 5 * (v >> 6) + lanes[v >> 4 & 3];
			pulses = 2;
		} else {
			static const uint8_t lanes[4][2][2] = { { { 0, 2 }, { 1, 3 } }, { { 0, 3 }, { 2, 4 } }, { { 0, 2 }, { 1, 4 } }, { { 0, 3 }, { 1, 4 } } };
			int const v = take(bits, 7);
			at[0] = 5 * (v & 7) + lanes[sub][v >> 6][0];
			at[1] = 5 * (v >> 3 & 7) + lanes[sub][v >> 6][1];
			pulses = 2;
		}
		int const signs = take(bits, pulses);
		for (int i = 0; i < pulses; i++) {
			c[at[i]] += signs >> i & 1 ? 1 : -1;
		}
	}
}

// --- The gains (clause 5.8, and 6.1 from (66) on)

// What the code's gain should be, from the last four
static double foretold(const struct AmrDecoder* d, int mode, const double* c) {
	static const double means[8] = { 33, 33, 33, 28.75, 30, 36, 33, 36 };
	double energy = 0;
	for (int n = 0; n < SUB; n++) {
		energy += c[n] * c[n];
	}
	double const level = 0.68 * d->errors[0] + 0.58 * d->errors[1] + 0.34 * d->errors[2] + 0.19 * d->errors[3] + means[mode];
	return energy > 0 ? exp2_(level * (0.05 * 3.32192809488736235)) / sqrt(energy / SUB) : 0;
}

static void remember(struct AmrDecoder* d, double factor) {
	memmove(d->errors + 1, d->errors, 3 * sizeof(*d->errors));
	d->errors[0] = decibels(factor);
}

// (70) to (74): the code's gain, steadied while the sound is steady
static double steadied(struct AmrDecoder* d, int mode, const double* pairs, double gain) {
	double differs = 0, mean = 0;
	for (int i = 0; i < 10; i++) {
		differs += fabs(d->meanLines[i] - pairs[i]) / (fabs(d->meanLines[i]) > 1e-4 ? fabs(d->meanLines[i]) : 1e-4);
	}
	d->unsteady = differs > 0.65 ? d->unsteady + (d->unsteady < 100) : 0;
	if (d->unsteady > 10) {
		d->sinceUnsteady = 0;
	}
	double k = within(differs - 0.4, 0, 0.25) * 4;
	if (d->sinceUnsteady < 40) {
		k = 1;
		d->sinceUnsteady++;
	}
	memmove(d->codeGains + 1, d->codeGains, 4 * sizeof(*d->codeGains));
	d->codeGains[0] = gain;
	for (int i = 0; i < 5; i++) {
		mean += d->codeGains[i] / 5;
	}
	return mode <= M670 || mode == M102 ? gain * k + mean * (1 - k) : gain;
}

// Spreads the few pulses there are (6.1, 5)
static void spreadOut(struct AmrDecoder* d, int mode, double pitchGain, double codeGain, double before, double* c) {
	int low = 0, spread = pitchGain < 0.6 ? 0 : pitchGain < 0.9 ? 1 : 2;
	memmove(d->pitchGains + 1, d->pitchGains, 4 * sizeof(*d->pitchGains));
	d->pitchGains[0] = pitchGain;
	for (int i = 0; i < 5; i++) {
		low += d->pitchGains[i] < 0.6;
	}
	d->onset = codeGain > 2 * before ? 2 : d->onset - (d->onset > 0);
	if (!d->onset) {
		spread = low > 2 ? 0 : spread;
		spread = spread > d->spread + 1 ? d->spread + 1 : spread;
	} else if (spread < 2) {
		spread++;
	}
	d->spread = spread;
	if (spread < 2 && (mode <= M670 || mode == M795)) {
		const int16_t* const shape = mode == M795 ? (spread ? medium795 : strong795) : spread ? medium : strong;
		double from[SUB];
		memcpy(from, c, sizeof(from));
		memset(c, 0, sizeof(from));
		for (int p = 0; p < SUB; p++) {
			for (int n = 0; from[p] != 0 && n < SUB; n++) {
				c[(p + n) % SUB] += from[p] * shape[n] / 32768;
			}
		}
	}
}

// --- Out through the filters

// 1 / A(z), (79). Says whether it stayed within 16 bits.
static bool synthesize(const double* a, const double* u, const double* memory, double* s) {
	bool fits = true;
	for (int n = 0; n < SUB; n++) {
		double y = u[n];
		for (int i = 1; i <= 10; i++) {
			y -= a[i] * (n >= i ? s[n - i] : memory[10 + n - i]);
		}
		fits &= y >= -32768 && y <= 32767;
		s[n] = y;
	}
	return fits;
}

static double energyOf(const double* s) {
	double sum = 0;
	for (int n = 0; n < SUB; n++) {
		sum += s[n] * s[n];
	}
	return sum;
}

// The postfilter (6.2.1) and the high pass (6.2.2)
static void finish(struct AmrDecoder* d, int mode, const double* a, const double* s, int16_t* out) {
	double const zeros = mode >= M102 ? 0.7 : 0.55, poles = mode >= M102 ? 0.75 : 0.7;
	double top[11], bottom[11], left[SUB], y[SUB], h[22], r0 = 0, r1 = 0, z = 1, p = 1;
	for (int i = 0; i <= 10; i++, z *= zeros, p *= poles) {
		top[i] = a[i] * z;
		bottom[i] = a[i] * p;
	}
	for (int n = 0; n < SUB; n++) {
		left[n] = s[n];
		for (int i = 1; i <= 10; i++) {
			left[n] += top[i] * (n >= i ? s[n - i] : d->leftover[10 + n - i]);
		}
	}
	memcpy(d->leftover, s + 30, sizeof(d->leftover));
	synthesize(bottom, left, d->shaped, y);
	memcpy(d->shaped, y + 30, sizeof(d->shaped));
	for (int n = 0; n < 22; n++) {
		h[n] = n <= 10 ? top[n] : 0;
		for (int i = 1; i <= 10 && i <= n; i++) {
			h[n] -= bottom[i] * h[n - i];
		}
		r0 += h[n] * h[n];
		r1 += n ? h[n] * h[n - 1] : 0;
	}
	double const tilt = r1 > 0 ? 0.8 * r1 / r0 : 0;
	for (int n = 0; n < SUB; n++) {
		double const now = y[n];
		y[n] -= tilt * d->tilt;
		d->tilt = now;
	}
	double const has = energyOf(y), wants = energyOf(s), level = has > 0 ? sqrt(wants / has) : 0;
	for (int n = 0; n < SUB; n++) {
		d->level = 0.9 * d->level + 0.1 * level;
		double const x = y[n] * d->level;
		double const v = 0.939819335 * x - 1.879638672 * d->in[0] + 0.939819335 * d->in[1] + 1.933105469 * d->out[0] - 0.935913085 * d->out[1];
		d->in[1] = d->in[0];
		d->in[0] = x;
		d->out[1] = d->out[0];
		d->out[0] = v;
		double const loud = within(2 * v, -32768, 32767);
		out[n] = (int16_t) (loud < 0 ? loud - 0.5 : loud + 0.5 > 32767 ? 32767 : loud + 0.5);
	}
	// (Once it's silent, stay clear of numbers so small that they're slow)
	for (int i = 0; i < 2; i++) {
		d->out[i] = fabs(d->out[i]) < 1e-30 ? 0 : d->out[i];
	}
}

void amrStart(struct AmrDecoder* d) {
	*d = (struct AmrDecoder) { .lag = 40, .level = 1, .sinceUnsteady = 0 };
	static const int16_t first[10] = { 30000, 26000, 21000, 15000, 8000, 0, -8000, -15000, -21000, -26000 };
	for (int i = 0; i < 10; i++) {
		d->lines[i] = d->meanLines[i] = first[i] / 32768.0;
	}
	for (int i = 0; i < 4; i++) {
		d->errors[i] = -14;
	}
}

void amrFrame(struct AmrDecoder* d, int mode, const uint8_t* bits, int16_t* out) {
	double pairs[4][10];
	readLines(d, mode, &bits, pairs);
	int pair475 = 0;
	for (int sub = 0; sub < 4; sub++) {
		double* const u = d->past + PAST + sub * SUB;
		double a[11], v[SUB], c[SUB], louder[SUB], s[SUB], pitchGain = 0, factor;
		int sixths;
		filterOf(pairs[sub], a);
		int const lag = readLag(d, mode, sub, &bits, &sixths);
		oldExcitation(u, lag, sixths, v);
		if (mode == M122) {
			pitchGain = pitchGains[take(&bits, 4)] / 16384.0;
			d->sharpness = pitchGain > 1 ? 1 : pitchGain;
		}
		readCode(mode, sub, &bits, c);
		for (int n = lag; n < SUB; n++) {
			c[n] += d->sharpness * c[n - lag];
		}
		if (mode == M122) {
			factor = codeGains[take(&bits, 5)] / 2048.0;
		} else if (mode == M795) {
			pitchGain = pitchGains[take(&bits, 4)] / 16384.0;
			factor = codeGains[take(&bits, 5)] / 2048.0;
		} else {
			const int16_t* pair;
			if (mode == M475) {
				if (!(sub & 1)) {
					pair475 = take(&bits, 8);
				}
				pair = gains475 + 4 * pair475 + 2 * (sub & 1);
			} else {
				pair = mode >= M670 ? gainsHigh + 2 * take(&bits, 7) : gainsLow + 2 * take(&bits, 6);
			}
			pitchGain = pair[0] / 16384.0;
			factor = pair[1] / 4096.0;
		}
		double const codeGain = foretold(d, mode, c) * factor, before = d->codeGains[0];
		remember(d, factor);
		if (mode != M122 && (mode != M475 || !(sub & 1))) {
			d->sharpness = pitchGain > 0.8 ? 0.8 : pitchGain;
		}
		for (int n = 0; n < SUB; n++) {
			u[n] = pitchGain * v[n] + codeGain * c[n];
		}
		// What's heard isn't quite what's remembered
		double const steady = steadied(d, mode, pairs[sub], codeGain);
		spreadOut(d, mode, pitchGain, codeGain, before, c);
		for (int n = 0; n < SUB; n++) {
			louder[n] = pitchGain * v[n] + steady * c[n];
		}
		if (pitchGain > 0.5) {
			// (76) has 0.5 at 10.2 too, but 3GPP's own output, in the test sequences, is nearer to 0.25
			double const wants = energyOf(louder), more = (mode >= M102 ? 0.25 : 0.5) * within(pitchGain, 0, mode == M122 ? 1 : 0.8) * pitchGain;
			for (int n = 0; n < SUB; n++) {
				louder[n] += more * v[n];
			}
			double const has = energyOf(louder), scale = has > 0 ? sqrt(wants / has) : 0;
			for (int n = 0; n < SUB; n++) {
				louder[n] *= scale;
			}
		}
		if (!synthesize(a, louder, d->speech, s)) {
			for (double* p = d->past; p < u + SUB; p++) {
				*p /= 4;
			}
			synthesize(a, u, d->speech, s);
			for (int n = 0; n < SUB; n++) {
				s[n] = within(s[n], -32768, 32767);
			}
		}
		memcpy(d->speech, s + 30, sizeof(d->speech));
		finish(d, mode, a, s, out + sub * SUB);
	}
	for (int i = 0; i < 10; i++) {
		d->meanLines[i] = 0.84 * d->meanLines[i] + 0.16 * pairs[3][i];
	}
	memmove(d->past, d->past + AMR_SAMPLES, PAST * sizeof(*d->past));
	for (int i = 0; i < PAST; i++) {
		d->past[i] = fabs(d->past[i]) < 1e-30 ? 0 : d->past[i];
	}
}

int16_t* phoneAmr(const uint8_t* data, size_t size, size_t* count) {
	enum { MOST_FRAMES = 50 * 60 * 10 };
	static const uint8_t bytes[16] = { 12, 13, 15, 17, 19, 20, 26, 31, 5 };
	if (size < 7 || memcmp(data, "#!AMR\n", 6)) {
		return NULL;
	}
	size_t frames = 0;
	for (size_t at = 6; at < size && frames < MOST_FRAMES; at += 1u + bytes[data[at] >> 3 & 15]) {
		frames++;
	}
	int16_t* const out = calloc(frames, AMR_SAMPLES * sizeof(*out));
	if (!out) {
		return NULL;
	}
	struct AmrDecoder d;
	amrStart(&d);
	const uint8_t* p = data + 6;
	size_t made = 0;
	while (made < frames) {
		int const mode = *p >> 3 & 15, good = *p >> 2 & 1;
		p++;
		if ((size_t) (data + size - p) < bytes[mode]) {
			break;
		}
		if (mode < 8 && good) {
			const uint8_t* order = bitOrder;
			uint8_t bits[AMR_MOST_BITS];
			for (int i = 0; i < mode; i++) {
				order += frameBits[i];
			}
			for (int i = 0; i < frameBits[mode]; i++) {
				bits[order[i]] = p[i >> 3] >> (7 - (i & 7)) & 1;
			}
			amrFrame(&d, mode, bits, out + made * AMR_SAMPLES);
		}
		p += bytes[mode];
		made++;
	}
	*count = made * AMR_SAMPLES;
	return out;
}
