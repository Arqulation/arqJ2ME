/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "phone/package.h"
#include "vm/internal.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Whether files that lie can hurt the machine: built with the sanitizers, it only has to come to its end.
//
// vmfuzz check <game>...
//   loads each game (.jar or .zip) and checks the code of all its methods; a line for each game
// vmfuzz classes <program.jar> <class> <first seed> <rounds>
//   changes a few bytes of the program's files each round, and runs what comes of it for some frames
// vmfuzz states <program.jar> <class> <first seed> <rounds>
//   changes a few bytes of its save states instead

static char last[256];

static void nothing(void* user, const char* text, size_t length) { (void) user, (void) text, (void) length; }
static void keep(void* user, const char* text) { (void) user; snprintf(last, sizeof(last), "%s", text); }

static uint32_t seed;
static uint32_t number(uint32_t under) {
	seed = seed * 1664525 + 1013904223;
	return (uint32_t) ((uint64_t) (seed ^ seed >> 15) * under >> 32);
}

static uint8_t* readFile(const char* path, size_t* size) {
	FILE* const f = fopen(path, "rb");
	if (!f) {
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	*size = (size_t) ftell(f);
	rewind(f);
	uint8_t* const data = malloc(*size + 1);
	bool const good = data && fread(data, 1, *size, f) == *size;
	fclose(f);
	return good ? data : NULL;
}

static int check(int count, char** games) {
	int wrong = 0;
	for (int i = 0; i < count; i++) {
		size_t size = 0;
		uint8_t* const data = readFile(games[i], &size);
		struct Package package;
		const char* error = "it can't be read";
		if (!data || !packageOpen(&package, data, size, &error)) {
			printf("%d: %s\n", i, error);
			free(data);
			wrong++;
			continue;
		}
		free(data);
		char why[256], profile[64] = "?";
		packageAttribute(&package, "MicroEdition-Profile", profile, sizeof(profile));
		struct VmConfig const config = { .jar = package.jar, .jarSize = package.jarSize, .heapSize = 1 << 20, .print = nothing, .log = keep };
		struct Vm* const vm = vmOpen(&config, why, sizeof(why));
		if (!vm) {
			printf("%d: %s\n", i, why);
			wrong++;
		} else {
			int classes = 0, broken = 0, methods = 0, bad = 0;
			last[0] = 0;
			for (uint32_t c = FIRST_CLASS; c < vm->classCount; c++) {
				struct Class* const class = vm->classes[c];
				if (class->library) {
					continue;
				}
				classes++;
				broken += class->broken;
				for (int m = 0; m < class->methodCount; m++) {
					if (class->methods[m].codeLength) {
						methods++;
						bad += !checkMethod(vm, &class->methods[m]);
					}
				}
			}
			printf("%d: %s, %d classes, %d without what they extend, %d methods, %d bad%s%s\n", i, profile, classes, broken, methods, bad,
				bad ? ": " : "", bad ? last : "");
			wrong += bad > 0;
			vmClose(vm);
		}
		packageClose(&package);
	}
	return wrong;
}

// The program again with its files stored, so a changed byte is a changed byte of a class
static uint8_t* store(const uint8_t* data, size_t size, size_t* stored) {
	mz_zip_archive from = { 0 }, to = { 0 };
	void* out = NULL;
	if (mz_zip_reader_init_mem(&from, data, size, 0) && mz_zip_writer_init_heap(&to, 0, size * 4)) {
		for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&from); i++) {
			char name[512];
			size_t length = 0;
			mz_zip_reader_get_filename(&from, i, name, sizeof(name));
			void* const file = mz_zip_reader_extract_to_heap(&from, i, &length, 0);
			mz_zip_writer_add_mem(&to, name, file, length, MZ_NO_COMPRESSION);
			mz_free(file);
		}
		mz_zip_writer_finalize_heap_archive(&to, &out, stored);
	}
	mz_zip_reader_end(&from);
	mz_zip_writer_end(&to);
	return out;
}

static void change(uint8_t* data, size_t size, size_t from) {
	for (uint32_t n = 1 + number(6); n; n--) {
		size_t const at = from + number((uint32_t) (size - from));
		data[at] = number(2) ? (uint8_t) number(256) : (uint8_t) (data[at] ^ 1u << number(8));
	}
}

static int fuzz(bool states, const char* path, const char* class, uint32_t first, int rounds) {
	size_t size = 0, stored = 0;
	uint8_t* const data = readFile(path, &size);
	uint8_t* const jar = data ? store(data, size, &stored) : NULL;
	if (!jar) {
		fprintf(stderr, "vmfuzz: can't read %s\n", path);
		return 2;
	}
	uint8_t* const copy = malloc(stored);
	int opened = 0, went = 0, loaded = 0;
	for (int round = 0; round < rounds; round++) {
		seed = (first + (uint32_t) round) * 2654435761u;
		memcpy(copy, jar, stored);
		if (!states) {
			change(copy, stored, 0);
		}
		struct VmConfig const config = { .jar = copy, .jarSize = stored, .heapSize = 1 << 20, .startMs = 1000000000000, .main = class,
			.print = nothing, .log = keep };
		char why[256];
		struct Vm* const vm = vmOpen(&config, why, sizeof(why));
		if (!vm) {
			continue;
		}
		opened++;
		int const before = states ? 1 + (int) number(20) : 12;
		for (int i = 0; i < before && vmRunning(vm); i++) {
			vmFrame(vm, 60000);
		}
		if (states) {
			size_t const length = vmStateSize(vm);
			uint8_t* const state = malloc(length);
			vmSave(vm, state);
			// (Half the time the part before the heap, where the numbers that matter are)
			change(state, number(2) ? sizeof(struct VmState) : length, 0);
			if (vmLoad(vm, state, length)) {
				loaded++;
				for (int i = 0; i < 12 && vmRunning(vm); i++) {
					vmFrame(vm, 60000);
				}
			}
			free(state);
		}
		went += vmRunning(vm);
		vmClose(vm);
	}
	printf("%s: %d rounds, %d opened, %d states loaded, %d still running\n", class, rounds, opened, loaded, went);
	free(copy);
	mz_free(jar);
	free(data);
	return 0;
}

int main(int argc, char** argv) {
	if (argc > 2 && !strcmp(argv[1], "check")) {
		return check(argc - 2, argv + 2) ? 1 : 0;
	}
	if (argc == 6 && (!strcmp(argv[1], "classes") || !strcmp(argv[1], "states"))) {
		return fuzz(argv[1][0] == 's', argv[2], argv[3], (uint32_t) atoi(argv[4]), atoi(argv[5]));
	}
	fprintf(stderr, "usage: vmfuzz check <game>... | vmfuzz classes|states <program.jar> <class> <first seed> <rounds>\n");
	return 2;
}
