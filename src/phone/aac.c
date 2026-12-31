/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// AAC recordings, by way of FAAD2, in deps/faad2. It's built to work in whole numbers, so every host makes the same
// samples: they're part of the phone's memory, and so of its states.

#include "phone/phone.h"

#include "neaacdec.h"

#include <stdlib.h>
#include <string.h>

static NeAACDecHandle decoder(void) {
	NeAACDecHandle const d = NeAACDecOpen();
	NeAACDecConfigurationPtr const c = d ? NeAACDecGetCurrentConfiguration(d) : NULL;
	if (c) {
		c->outputFormat = FAAD_FMT_16BIT;
		c->downMatrix = 1;            // (more than two channels are made two)
		c->dontUpSampleImplicitSBR = 1;
		NeAACDecSetConfiguration(d, c);
	}
	return d;
}

// One frame. How many bytes it took, 0 when it can't be read; full: there's no room for more
static size_t frame(NeAACDecHandle d, struct Recording* kept, const uint8_t* data, size_t size, bool* full) {
	NeAACDecFrameInfo info;
	const int16_t* const pcm = NeAACDecDecode(d, &info, (unsigned char*) data, (unsigned long) size);
	if (info.error || info.bytesconsumed > size) {
		return 0;
	}
	if (pcm && info.samples && (info.channels == 1 || info.channels == 2) && info.samplerate >= 8000 && info.samplerate <= 96000) {
		*full = !keepSound(kept, pcm, (int) (info.samples / info.channels), info.channels, (int) info.samplerate);
	}
	return info.bytesconsumed;
}

bool phoneAac(const uint8_t* data, size_t size, struct Tune* tune) {
	NeAACDecHandle const d = size < 1 << 25 ? decoder() : NULL;
	unsigned long rate = 0;
	unsigned char channels = 0;
	struct Recording kept = { 0 };
	bool full = false;
	long const start = d ? NeAACDecInit(d, (unsigned char*) data, (unsigned long) size, &rate, &channels) : -1;
	if (start >= 0) {
		for (size_t at = (size_t) start, took = 1; took && !full && at < size; at += took) {
			took = frame(d, &kept, data + at, size - at, &full);
		}
	}
	if (d) {
		NeAACDecClose(d);
	}
	return keptSound(&kept, tune);
}

bool phoneAacFrames(const uint8_t* config, size_t configSize, const uint8_t* frames, size_t size, struct Tune* tune) {
	uint8_t about[64];
	NeAACDecHandle const d = configSize >= 2 && configSize <= sizeof(about) ? decoder() : NULL;
	unsigned long rate = 0;
	unsigned char channels = 0;
	struct Recording kept = { 0 };
	bool full = false;
	if (d) {
		memcpy(about, config, configSize);
		if (about[0] >> 3 == 29) {   // (two channels put into one, and how to get them back: one is all a phone's speaker has)
			about[0] = (uint8_t) (5 << 3 | (about[0] & 7));
		}
		if (NeAACDecInit2(d, about, (unsigned long) configSize, &rate, &channels) >= 0) {
			for (size_t at = 0; !full && size - at > 4;) {
				size_t const length = (size_t) frames[at] << 24 | (size_t) frames[at + 1] << 16 | (size_t) frames[at + 2] << 8 | frames[at + 3];
				at += 4;
				if (!length || length > size - at) {
					break;
				}
				frame(d, &kept, frames + at, length, &full);
				at += length;
			}
		}
		NeAACDecClose(d);
	}
	return keptSound(&kept, tune);
}
