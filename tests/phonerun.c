/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "phone/phone.h"
#include "vm/internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// phonerun <game.jar|.zip> [options]: runs a game as the core does, without a frontend.
//   -z WxH          the screen (240x320)
//   -l LAYOUT       whose key codes: 0, 1 (Siemens), 2 (Motorola) or 3 (LG)
//   -f FRAMES       how many (600)
//   -b BUDGET       a frame's work (400000)
//   -n MS           the phone's clock at the start, since 1970 (1000000000000)
//   -k FRAME:KEY,.. keys pressed for six frames each: 0-9 * # u d l r f(ire) a (left soft) b (right soft) c(lear), or
//                   @X:Y for a touch, or @X:Y:X2:Y2 for a swipe
//   -g FRAME:X:Y,.. the phone tilted from this frame on: what its sensor feels along x and y, in cm/s^2
//   -d FRAME,..     pictures of these frames, to PREFIX-FRAME.ppm
//   -o PREFIX
//   -s FILE         the sound, as 16-bit samples, two sides, 44100 a second
//   -p              the sound as from the phone's own speaker
//   -w FILE         the record stores, read before and written after, and the phone's files in FILE.files
//   -r              every 16th frame's state is saved, and the frame after it has to be the same again
//   -t -c           time taken, and the last state's checksum
//   -q              nothing the game prints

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
		printf("%s\n", text);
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

static uint64_t checksum(const void* data, size_t size) {
	const uint8_t* const p = data;
	uint64_t h = 14695981039346656037u;
	for (size_t i = 0; i < size; i++) {
		h = (h ^ p[i]) * 1099511628211u;
	}
	return h;
}

static bool dumped(const char* list, int frame) {
	for (const char* p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
		if (atoi(p) == frame) {
			return true;
		}
	}
	return false;
}

static void picture(const struct Phone* phone, const char* prefix, int frame) {
	char path[1024];
	snprintf(path, sizeof(path), "%s-%d.ppm", prefix, frame);
	FILE* const f = fopen(path, "wb");
	const struct PhoneState* const s = phone->state;
	if (f) {
		fprintf(f, "P6\n%d %d\n255\n", s->width, s->height);
		for (int i = 0; i < s->width * s->height; i++) {
			uint8_t const rgb[3] = { (uint8_t) (s->screen[i] >> 16), (uint8_t) (s->screen[i] >> 8), (uint8_t) s->screen[i] };
			fwrite(rgb, 1, 3, f);
		}
		fclose(f);
	}
}

// -v's: every static number of a class at a frame
static void showStatics(const struct Vm* vm, const char* list, int frame) {
	for (const char* p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
		char name[128];
		int at = 0;
		if (sscanf(p, "%d:%127[^,]", &at, name) != 2 || at != frame) {
			continue;
		}
		printf("frame %d %s:", frame, name);
		for (uint32_t i = 0; i < vm->classCount; i++) {
			const struct Class* const c = vm->classes[i];
			for (uint32_t f = 0; !strcmp(c->name, name) && f < c->fieldCount; f++) {
				if (c->fields[f].flags & 8) {
					int32_t const value = vm->statics[c->fields[f].at];
					const char* const desc = c->fields[f].desc;
					uint32_t length = 0;
					const void* const data = value && desc[0] == '[' && (desc[1] == 'B' || desc[1] == 'I') ? arrayData((struct Vm*) vm, (Ref) value, &length) : NULL;
					printf(" %s:%s=%d", c->fields[f].name, desc, value);
					for (uint32_t n = 0; data && n < length && n < 256; n++) {
						printf("%c%d", n ? ',' : '(', desc[1] == 'B' ? (int) ((const int8_t*) data)[n] : (int) ((const int32_t*) data)[n]);
					}
					printf(data ? ")" : "");
				}
			}
		}
		printf("\n");
	}
}

static struct PhoneInput inputAt(const char* keys, const char* tilts, int frame) {
	static const char names[] = "0123456789*#udlrfabc";
	struct PhoneInput in = { 0 };
	for (const char* p = keys; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
		int const from = atoi(p);
		const char* const what = strchr(p, ':');
		if (!what || frame < from || frame >= from + 6) {
			continue;
		}
		const char* const name = strchr(names, what[1]);
		if (what[1] == '@') {
			int x = 0, y = 0;
			int const given = sscanf(what + 2, "%d:%d:%d:%d", &in.touchX, &in.touchY, &x, &y);
			in.touching = given >= 2;
			if (given == 4) {
				in.touchX += (x - in.touchX) * (frame - from) / 5;
				in.touchY += (y - in.touchY) * (frame - from) / 5;
			}
		} else if (what[1] && name) {
			in.keys |= 1u << (name - names);
		}
	}
	for (const char* p = tilts; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
		int from = 0, x = 0, y = 0;
		if (sscanf(p, "%d:%d:%d", &from, &x, &y) == 3 && frame >= from) {
			in.tilt[0] = x;
			in.tilt[1] = y;
			in.tilt[2] = (int) sqrt(fmax(0, GRAVITY * GRAVITY - x * x - y * y)) - GRAVITY;
		}
	}
	return in;
}

int main(int argc, char** argv) {
	struct PhoneConfig config = { .width = 240, .height = 320, .heapSize = 16 << 20, .startMs = 1000000000000, .print = print, .log = logLine };
	FILE* sound = NULL;
	const char* keys = NULL;
	const char* watched = NULL;
	const char* tilts = NULL;
	const char* dumps = NULL;
	const char* prefix = "frame";
	const char* stores = NULL;
	char filesPath[4096];
	int frames = 600, budget = 400000, wrong = 0;
	bool speaker = false, states = false, timed = false, sum = false, find = false, trace = false;
	struct Drawn* drawn = NULL;
	for (int i = 2; i < argc; i++) {
		const char* const value = i + 1 < argc ? argv[i + 1] : "";
		switch (argv[i][0] == '-' ? argv[i][1] : 0) {
		case 'z': sscanf(value, "%dx%d", &config.width, &config.height); i++; break;
		case 'l': config.layout = (enum KeyLayout) atoi(value); i++; break;
		case 'f': frames = atoi(value); i++; break;
		case 'b': budget = atoi(value); i++; break;
		case 'n': config.startMs = atoll(value); i++; break;
		case 'k': keys = value; i++; break;
		case 'g': tilts = value; i++; break;
		case 'v': watched = value; i++; break;
		case 'd': dumps = value; i++; break;
		case 'o': prefix = value; i++; break;
		case 'w': stores = value; i++; break;
		case 's': sound = fopen(value, "wb"); i++; break;
		case 'r': states = true; break;
		case 't': timed = true; break;
		case 'c': sum = true; break;
		case 'm': drawn = calloc(1, sizeof(*drawn)); break;
		case 'a': find = true; break;
		case 'x': trace = true; break;
		case 'q': quiet = true; break;
		case 'p': speaker = true; break;
		default: fprintf(stderr, "phonerun: %s?\n", argv[i]); return 2;
		}
	}
	size_t size = 0;
	uint8_t* const data = argc > 1 ? readFile(argv[1], &size) : NULL;
	struct Package package;
	const char* why = "can't read the file";
	if (!data || !packageOpen(&package, data, size, &why)) {
		fprintf(stderr, "phonerun: %s\n", why);
		return 2;
	}
	free(data);
	config.package = &package;
	if (find) {
		struct timespec from, to;
		clock_gettime(CLOCK_MONOTONIC, &from);
		bool const found = phoneSize(&config, &config.width, &config.height);
		config.layout = phoneMaker(&config);
		clock_gettime(CLOCK_MONOTONIC, &to);
		printf("size %dx%d%s layout %d, %.3f s\n", config.width, config.height, found ? "" : " (a guess)", (int) config.layout,
			(double) (to.tv_sec - from.tv_sec) + (double) (to.tv_nsec - from.tv_nsec) / 1e9);
	}
	char error[256];
	struct Phone* const phone = phoneOpen(&config, error, sizeof(error));
	if (!phone) {
		fprintf(stderr, "phonerun: %s\n", error);
		return 1;
	}
	phone->drawn = drawn;
	phone->speaker = speaker;
	phone->vm->tracing = trace;
	if (stores) {
		size_t length = 0;
		uint8_t* const saved = readFile(stores, &length);
		if (saved && length == STORE_SIZE) {
			memcpy(phone->state->store, saved, length);
			storeCheck(phone->state->store);
		}
		free(saved);
		snprintf(filesPath, sizeof(filesPath), "%s.files", stores);
		uint8_t* const kept = phone->files ? readFile(filesPath, &length) : NULL;
		if (kept && length <= FILES_SIZE) {
			memcpy(phone->files, kept, length);
		}
		free(kept);
	}
	size_t const stateSize = vmStateSize(phone->vm);
	uint8_t* const before = malloc(stateSize);
	uint8_t* const after = malloc(stateSize);
	struct timespec from, to;
	clock_gettime(CLOCK_MONOTONIC, &from);
	int frame = 0, slowAt = 0;
	uint64_t heard = 0;
	double times[60] = { 0 }, second = 0, slowest = 0;   // (how long the last frames took, all of them, and the longest that was)
	for (; frame < frames && !phone->vm->s->exited; frame++) {
		struct PhoneInput const in = inputAt(keys, tilts, frame);
		if (states && frame % 16 == 15) {
			vmSave(phone->vm, before);
			phoneFrame(phone, &in, budget);
			vmSave(phone->vm, after);
			uint64_t const first = checksum(after, stateSize) ^ checksum((const uint8_t*) phone->audio, sizeof(phone->audio));
			if (!phoneLoad(phone, before, stateSize)) {
				printf("frame %d: its state doesn't load\n", frame);
				wrong++;
				break;
			}
			phoneFrame(phone, &in, budget);
			vmSave(phone->vm, after);
			if ((checksum(after, stateSize) ^ checksum((const uint8_t*) phone->audio, sizeof(phone->audio))) != first) {
				printf("frame %d: not the same again\n", frame);
				wrong++;
			}
		} else {
			struct timespec start, end;
			clock_gettime(CLOCK_MONOTONIC, &start);
			phoneFrame(phone, &in, budget);
			clock_gettime(CLOCK_MONOTONIC, &end);
			double const time = (double) (end.tv_sec - start.tv_sec) + (double) (end.tv_nsec - start.tv_nsec) / 1e9;
			second += time - times[frame % 60];
			times[frame % 60] = time;
			if (second > slowest) {
				slowest = second;
				slowAt = frame;
			}
		}
		showStatics(phone->vm, watched, frame);
		if (sound) {
			fwrite(phone->audio, 1, sizeof(phone->audio), sound);
		}
		heard = heard * 31 + checksum((const uint8_t*) phone->audio, sizeof(phone->audio));
		if (dumped(dumps, frame)) {
			picture(phone, prefix, frame);
		}
	}
	clock_gettime(CLOCK_MONOTONIC, &to);
	if (sound) {
		fclose(sound);
	}
	if (phone->vm->s->exited) {
		printf("exited at frame %d\n", frame);
	}
	if (timed) {
		double const took = (double) (to.tv_sec - from.tv_sec) + (double) (to.tv_nsec - from.tv_nsec) / 1e9;
		printf("%d frames, %.3f s, %.0f a second\n", frame, took, frame / took);
		if (slowest > 0 && frame >= 60) {
			printf("the slowest 60 of them, up to frame %d: %.0f a second\n", slowAt, 60 / slowest);
		}
	}
	for (int i = 0; drawn && i < DRAWN_BOXES && drawn->boxes[i].count; i++) {
		printf("drawn %d,%d %d,%d %d times\n", drawn->boxes[i].x0, drawn->boxes[i].y0, drawn->boxes[i].x1, drawn->boxes[i].y1, drawn->boxes[i].count);
	}
	for (int i = 0; drawn && i < DRAWN_PICTURES && drawn->pictures[i].count; i++) {
		printf("picture %dx%d at %d,%d %d times\n", drawn->pictures[i].width, drawn->pictures[i].height, drawn->pictures[i].x, drawn->pictures[i].y, drawn->pictures[i].count);
	}
	for (int i = 0; drawn && i < DRAWN_PICTURES && drawn->fills[i].count; i++) {
		printf("filled %dx%d at %d,%d %d times\n", drawn->fills[i].width, drawn->fills[i].height, drawn->fills[i].x, drawn->fills[i].y, drawn->fills[i].count);
	}
	free(drawn);
	if (sum) {
		vmSave(phone->vm, after);
		printf("state %016llx sound %016llx\n", (unsigned long long) checksum(after, stateSize), (unsigned long long) heard);
	}
	if (stores) {
		FILE* const f = fopen(stores, "wb");
		if (f) {
			fwrite(phone->state->store, 1, STORE_SIZE, f);
			fclose(f);
		}
		FILE* const g = phone->files ? fopen(filesPath, "wb") : NULL;
		if (g) {
			fwrite(phone->files, 1, filesLength(phone->files), g);
			fclose(g);
		}
	}
	free(before);
	free(after);
	phoneClose(phone);
	packageClose(&package);
	return wrong != 0;
}
