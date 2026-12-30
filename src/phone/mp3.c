/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// MP3 recordings, by way of dr_mp3, which the app has for discs' tracks. It's built here on its own, in plain C, so every
// host makes the same samples: they're part of the phone's memory, and so of its states.

#include "phone/phone.h"

#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#define DRMP3_API static
#define DRMP3_PRIVATE static
#define DR_MP3_NO_SIMD
#define DR_MP3_NO_STDIO
#define DR_MP3_IMPLEMENTATION
#include "deps/audio/dr_mp3.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

enum { MOST = 3 << 19 };   // samples kept: 36 s at 44.1 kHz. A longer one is kept at half the rate, or a quarter

// Layer 3, and a rate and bits that there are
static bool isFrame(const uint8_t* d) {
	return d[0] == 0xFF && (d[1] & 0xE6) == 0xE2 && (d[1] & 0x18) != 8 && d[2] >> 4 != 15 && (d[2] & 12) != 12;
}

// Where the first frame is: after the tags, and what some have there: zeros, or a frame of the encoder's own notes that
// has lost its start
static size_t firstFrame(const uint8_t* data, size_t size) {
	size_t at = 0;
	while (size - at >= 10 && !memcmp(data + at, "ID3", 3)) {
		size_t const tag = 10 + ((size_t) (data[at + 6] & 127) << 21 | (size_t) (data[at + 7] & 127) << 14 | (size_t) (data[at + 8] & 127) << 7 | (data[at + 9] & 127));
		if (tag >= size - at) {
			return size;
		}
		at += tag;
	}
	size_t const end = at + 4096;
	while ((at || !data[0]) && at < end && size - at >= 4 && !isFrame(data + at)) {
		at++;
	}
	return at;
}

bool phoneMp3(const uint8_t* data, size_t size, struct Tune* tune) {
	// (The name and so on at the end isn't a frame, and in a short file the decoder looks as far as that)
	size -= size >= 128 && !memcmp(data + size - 128, "TAG", 3) ? 128 : 0;
	size_t at = size < 1 << 25 ? firstFrame(data, size) : size;
	if (size - at < 4 || !isFrame(data + at)) {
		return false;
	}
	drmp3dec* const decoder = malloc(sizeof(*decoder));
	int16_t* const pcm = malloc(DRMP3_MAX_SAMPLES_PER_FRAME * sizeof(*pcm));
	int16_t* const out = malloc((MOST + DRMP3_MAX_SAMPLES_PER_FRAME) * sizeof(*out));
	size_t count = 0;
	int rate = 0, each = 1, sum = 0, summed = 0;   // each: how many samples go into one that's kept
	if (decoder && pcm && out) {
		drmp3dec_init(decoder);
		while (at < size) {
			drmp3dec_frame_info info = { 0 };
			int const got = drmp3dec_decode_frame(decoder, data + at, (int) (size - at), pcm, &info);
			if (info.frame_bytes <= 0) {
				break;
			}
			at += (size_t) info.frame_bytes;
			if (got <= 0 || info.channels < 1 || info.channels > 2 || info.sample_rate < 8000) {
				continue;
			}
			rate = rate ? rate : info.sample_rate;
			for (int i = 0; i < got; i++) {
				sum += info.channels == 2 ? (pcm[2 * i] + pcm[2 * i + 1]) / 2 : pcm[i];
				if (++summed >= each) {
					out[count++] = (int16_t) (sum / summed);
					sum = summed = 0;
				}
			}
			if (count >= MOST) {
				if (each == 4) {
					break;
				}
				for (size_t i = 0; i < count / 2; i++) {
					out[i] = (int16_t) ((out[2 * i] + out[2 * i + 1]) / 2);
				}
				count /= 2;
				each *= 2;
			}
		}
	}
	free(decoder);
	free(pcm);
	if (!count) {
		free(out);
		return false;
	}
	rate /= each;
	*tune = (struct Tune) { .data = (uint8_t*) out, .size = count * 2, .recorded = true, .rate = rate, .ms = (int32_t) ((uint64_t) count * 1000 / (unsigned) rate) };
	return true;
}
