/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ARQ_J2ME_AMR_H
#define ARQ_J2ME_AMR_H

// Speech in the AMR format (3GPP TS 26.090): 20 ms at a time, 160 samples at 8 kHz

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { AMR_HZ = 8000, AMR_SAMPLES = 160, AMR_MOST_BITS = 244 };

struct AmrDecoder {
	double past[154 + 160 + 1];         // the excitation: what's gone, then this frame's
	double lines[10], residual[10];     // the last frame's line spectral pairs, and what was left over of its frequencies
	double meanLines[10];
	double errors[4];                   // the code gain's last prediction errors, in dB
	double codeGains[5], pitchGains[5]; // the last subframes'
	double sharpness;
	double speech[10], leftover[10], shaped[10], tilt, level;   // the filters' memories
	double in[2], out[2];
	int unsteady, sinceUnsteady, spread, onset, lag;
};

void amrStart(struct AmrDecoder* d);

// One frame of speech, at the rate mode (0 is 4.75 kbit/s, 7 is 12.2): its bits, one to a byte, in the order of TS 26.090's table 9
void amrFrame(struct AmrDecoder* d, int mode, const uint8_t* bits, int16_t* out);

// The whole of an .amr file (RFC 4867, section 5), as samples to be freed; NULL when it isn't one
int16_t* phoneAmr(const uint8_t* data, size_t size, size_t* count);

#endif
