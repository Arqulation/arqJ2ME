/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "vm/vm.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// vmrun <program.jar> <class> [options]: runs a class's main, and prints what it prints.
//   -a TEXT     its argument
//   -f FRAMES   stop after so many (3600 without it)
//   -b BUDGET   a frame's work (400000)
//   -m BYTES    the heap (8388608)
//   -s          at every frame, save a state, run a frame, load it, and run the frame again: the state after has
//               to be the same, byte for byte. Every 16th is loaded into a second machine that has run nothing.
//   -t          the time it took, on stderr
//   -c          the last state's checksum, on stderr, to compare between hosts

static bool quiet;

static void print(void* user, const char* text, size_t length) {
	(void) user;
	if (!quiet) {
		fwrite(text, 1, length, stdout);
	}
}

static void logLine(void* user, const char* text) {
	(void) user;
	if (!quiet) {
		fprintf(stderr, "%s\n", text);
	}
}

static uint8_t* readFile(const char* path, size_t* size) {
	FILE* const f = fopen(path, "rb");
	if (!f || fseek(f, 0, SEEK_END)) {
		return NULL;
	}
	*size = (size_t) ftell(f);
	rewind(f);
	uint8_t* const data = malloc(*size + 1);
	bool const good = data && fread(data, 1, *size, f) == *size;
	fclose(f);
	return good ? data : NULL;
}

static uint64_t checksum(const uint8_t* data, size_t size) {
	uint64_t h = 14695981039346656037u;
	for (size_t i = 0; i < size; i++) {
		h = (h ^ data[i]) * 1099511628211u;
	}
	return h;
}

static double seconds(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double) t.tv_sec + (double) t.tv_nsec / 1e9;
}

int main(int argc, char** argv) {
	if (argc < 3) {
		fprintf(stderr, "usage: vmrun <program.jar> <class> [-a text] [-f frames] [-b budget] [-m heap] [-s] [-t] [-c]\n");
		return 2;
	}
	struct VmConfig config = { .main = argv[2], .heapSize = 8 << 20, .startMs = 1000000000000, .print = print, .log = logLine };
	int frames = 3600, budget = 400000;
	bool states = false, timed = false, sum = false;
	for (int i = 3; i < argc; i++) {
		const char* const value = i + 1 < argc ? argv[i + 1] : "";
		switch (argv[i][0] == '-' ? argv[i][1] : 0) {
		case 'a': config.argument = value; i++; break;
		case 'f': frames = atoi(value); i++; break;
		case 'b': budget = atoi(value); i++; break;
		case 'm': config.heapSize = (uint32_t) atol(value); i++; break;
		case 's': states = true; break;
		case 't': timed = true; break;
		case 'c': sum = true; break;
		default: fprintf(stderr, "vmrun: %s?\n", argv[i]); return 2;
		}
	}
	config.jar = readFile(argv[1], &config.jarSize);
	if (!config.jar) {
		fprintf(stderr, "vmrun: can't read %s\n", argv[1]);
		return 2;
	}
	char error[256];
	struct Vm* const vm = vmOpen(&config, error, sizeof(error));
	struct Vm* const other = states ? vmOpen(&config, error, sizeof(error)) : NULL;
	if (!vm || (states && !other)) {
		fprintf(stderr, "vmrun: %s\n", error);
		return 2;
	}
	size_t const size = vmStateSize(vm);
	uint8_t* const before = malloc(size);
	uint8_t* const after = malloc(size);
	uint8_t* const again = malloc(size);
	double const start = seconds();
	int frame = 0, result = 0;
	for (; frame < frames && vmRunning(vm); frame++) {
		if (!states) {
			vmFrame(vm, budget);
			continue;
		}
		vmSave(vm, before);
		quiet = true;
		vmFrame(vm, budget);
		vmSave(vm, after);
		struct Vm* const second = frame % 16 ? vm : other;
		if (!vmLoad(second, before, size)) {
			fprintf(stderr, "vmrun: frame %d: the state doesn't load\n", frame);
			return 1;
		}
		quiet = second != vm;
		vmFrame(second, budget);
		vmSave(second, again);
		if (second != vm) {
			quiet = false;
			if (!vmLoad(vm, before, size)) {
				fprintf(stderr, "vmrun: frame %d: the state doesn't load where it was made\n", frame);
				return 1;
			}
			vmFrame(vm, budget);
			if (memcmp(after, again, size)) {
				fprintf(stderr, "vmrun: frame %d: another machine goes on differently\n", frame);
				return 1;
			}
			vmSave(vm, again);
		}
		quiet = false;
		if (memcmp(after, again, size)) {
			size_t at = 0;
			while (after[at] == again[at]) {
				at++;
			}
			fprintf(stderr, "vmrun: frame %d: a loaded state goes on differently (byte %zu)\n", frame, at);
			return 1;
		}
	}
	double const took = seconds() - start;
	fflush(stdout);
	if (vmRunning(vm)) {
		fprintf(stderr, "vmrun: still running after %d frames\n", frame);
		result = 3;
	}
	if (timed) {
		fprintf(stderr, "%d frames in %.3f s, %u collections\n", frame, took, vm->s->collections);
	}
	if (sum && after) {
		vmSave(vm, after);
		fprintf(stderr, "state %016llx after %d frames\n", (unsigned long long) checksum(after, size), frame);
	}
	free(before);
	free(after);
	free(again);
	vmClose(vm);
	vmClose(other);
	free((void*) config.jar);
	return result;
}
