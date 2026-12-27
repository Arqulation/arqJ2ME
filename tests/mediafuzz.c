/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Gives the picture and sound readers every file in a game, as it is and then damaged, to be run with the
// sanitizers on.
// mediafuzz <game.jar or .zip>... [-n times each is damaged]

#include "phone/phone.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>

static uint32_t seed = 1;
static uint32_t roll(void) { return seed = seed * 1664525u + 1013904223u, seed >> 8; }

static int read_(const uint8_t* data, size_t size) {
	int w, h, read = 0;
	bool alpha;
	uint32_t* pixels = phonePng(data, size, &w, &h, &alpha);
	read += pixels != NULL;
	free(pixels);
	pixels = phoneJpeg(data, size, &w, &h);
	read += pixels != NULL;
	free(pixels);
	pixels = phoneBmp(data, size, &w, &h);
	read += pixels != NULL;
	free(pixels);
	pixels = phoneGif(data, size, &w, &h, &alpha);
	read += pixels != NULL;
	free(pixels);
	for (int kind = 0; kind < 2; kind++) {
		struct Tune tune = { 0 };
		if (phoneTune(data, size, (enum TuneKind) kind, &tune)) {
			read++;
			free(tune.data);
		}
	}
	return read;
}

int main(int argc, char** argv) {
	int times = 20, whole = 0, damaged = 0;
	soundTables();
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-n") && i + 1 < argc) {
			times = atoi(argv[++i]);
			continue;
		}
		FILE* const f = fopen(argv[i], "rb");
		if (!f) {
			continue;
		}
		fseek(f, 0, SEEK_END);
		size_t const size = (size_t) ftell(f);
		rewind(f);
		uint8_t* const file = malloc(size + 1);
		size_t const got = fread(file, 1, size, f);
		fclose(f);
		struct Package package;
		const char* why;
		mz_zip_archive zip = { 0 };
		if (packageOpen(&package, file, got, &why)) {
			mz_zip_reader_init_mem(&zip, package.jar, package.jarSize, 0);
			for (mz_uint k = 0; k < mz_zip_reader_get_num_files(&zip); k++) {
				size_t length = 0;
				uint8_t* const data = mz_zip_reader_extract_to_heap(&zip, k, &length, 0);
				if (!data || length < 8 || length > 200000 || !read_(data, length)) {
					mz_free(data);
					continue;
				}
				whole++;
				for (int n = 0; n < times; n++) {
					// (Its own block, so a read past its end is caught)
					size_t const cut = roll() % 4 ? length : 1 + roll() % length;
					uint8_t* const copy = malloc(cut);
					memcpy(copy, data, cut);
					for (uint32_t c = 1 + roll() % 6; c; c--) {
						copy[roll() % 3 ? roll() % (cut < 80 ? cut : 80) : roll() % cut] = (uint8_t) (roll() % 3 ? roll() : roll() % 2 * 255);
					}
					damaged += read_(copy, cut);
					free(copy);
				}
				mz_free(data);
			}
			mz_zip_reader_end(&zip);
			packageClose(&package);
		}
		free(file);
	}
	printf("%d files read, and %d damaged ones\n", whole, damaged);
	return 0;
}
