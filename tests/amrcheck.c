/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// How near the AMR decoder comes to 3GPP's own, on the test sequences of TS 26.074.
// amrcheck <sequence.COD> <sequence.OUT>...

#include "phone/amr.h"

#include <math.h>
#include <stdio.h>

int main(int argc, char** argv) {
	for (int i = 1; i + 1 < argc; i += 2) {
		FILE* const cod = fopen(argv[i], "rb");
		FILE* const out = fopen(argv[i + 1], "rb");
		if (!cod || !out) {
			return 1;
		}
		struct AmrDecoder d;
		amrStart(&d);
		uint8_t frame[500], bits[AMR_MOST_BITS];
		int16_t mine[AMR_SAMPLES];
		uint8_t theirs[2 * AMR_SAMPLES];
		double signal = 0, noise = 0, worst = 200;
		int frames = 0, worstAt = 0;
		for (; fread(frame, 1, 500, cod) == 500 && fread(theirs, 1, sizeof(theirs), out) == sizeof(theirs); frames++) {
			int const mode = frame[2 * 245];
			for (int k = 0; k < AMR_MOST_BITS; k++) {
				bits[k] = frame[2 * (k + 1)] & 1;
			}
			amrFrame(&d, mode & 7, bits, mine);
			if (frames < 2) {
				amrStart(&d);   // (homing frames, which start a decoder afresh)
				continue;
			}
			double s = 0, n = 0;
			for (int k = 0; k < AMR_SAMPLES; k++) {
				double const t = (int16_t) (theirs[2 * k] | theirs[2 * k + 1] << 8), e = (mine[k] & ~7) - t;
				s += t * t;
				n += e * e;
			}
			signal += s;
			noise += n;
			double const db = 10 * log10((s + 1) / (n + 1));
			if (s > 1e7 && db < worst) {
				worst = db;
				worstAt = frames;
			}
		}
		fclose(cod);
		fclose(out);
		printf("%s: %d frames, %.1f dB, the worst frame %.1f dB (%d)\n", argv[i], frames, 10 * log10((signal + 1) / (noise + 1)), worst, worstAt);
	}
}
