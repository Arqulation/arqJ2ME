/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Starting the phone, its keys and touch, and the class library's arq/Phone.

#include "phone/phone.h"
#include "vm/internal.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>

enum { REPEAT_FIRST = 30, REPEAT_NEXT = 6 };   // frames a key is held before it repeats, and between repeats
enum { ANSWER_WITHIN = 45 };                   // frames a game has to show that it took a key

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

static void unpark(struct Vm* vm) {
	struct PhoneState* const s = phoneOf(vm)->state;
	int const n = s->parked - 1;
	s->permit = 1;
	if (n >= 0 && n < VM_THREADS && vm->s->threads[n].state == THREAD_PARKED) {
		wakeThread(vm, &vm->s->threads[n]);
	}
	s->parked = 0;
}

void phonePost(struct Vm* vm, enum PhoneEventType type, int a, int b) {
	struct PhoneState* const s = phoneOf(vm)->state;
	if (s->eventCount < EVENTS) {
		s->events[(s->eventAt + s->eventCount++) % EVENTS] = (struct PhoneEvent) { (int32_t) type, a, b };
	}
	vmPatience(vm);
	unpark(vm);
}

// Along one side of the screen, and not past it
static int32_t moved(int32_t at, int move, int longest, int size) {
	enum { ACROSS = 72 };   // frames from end to end of the longer side
	int32_t const to = at + move * longest / ACROSS;
	return to < 0 ? 0 : to < size * 256 ? to : size * 256 - 1;
}

static uint32_t screenSum(const struct PhoneState* s) {
	return (uint32_t) mz_crc32(MZ_CRC32_INIT, (const uint8_t*) s->screen, sizeof(*s->screen) * (size_t) s->width * (size_t) s->height);
}

void phoneFrame(struct Phone* phone, const struct PhoneInput* input, int32_t budget) {
	struct PhoneState* const s = phone->state;
	struct Vm* const vm = phone->vm;
	if (!s->started) {
		storeCheck(s->store);
		if (phone->files) {
			filesCheck(phone->files);
		}
		s->pointerX = s->width * 128;
		s->pointerY = s->height * 128;
		s->started = 1;
	}
	for (int key = 0; key < PHONE_KEYS; key++) {
		uint32_t const bit = 1u << key;
		if ((input->keys ^ s->keys) & bit) {
			phonePost(vm, input->keys & bit ? EVENT_PRESS : EVENT_RELEASE, key, 0);
			if (input->keys & bit) {
				s->repeatKey = key;
				s->repeatIn = REPEAT_FIRST;
			}
		}
	}
	if (input->touching || input->tap || input->moveX || input->moveY) {
		s->answerIn = 0;   // what changes now may be for that
	} else if (input->keys & ~s->keys && !s->answerIn) {
		s->answerIn = ANSWER_WITHIN;
		s->before = screenSum(s);
	}
	s->keys = input->keys;
	if (s->keys >> (s->repeatKey & 31) & 1 && --s->repeatIn <= 0) {
		phonePost(vm, EVENT_REPEAT, s->repeatKey, 0);
		s->repeatIn = REPEAT_NEXT;
	}
	int const longest = s->width > s->height ? s->width : s->height;
	s->pointerX = moved(s->pointerX, input->moveX, longest, s->width);
	s->pointerY = moved(s->pointerY, input->moveY, longest, s->height);
	s->pointer = input->touching ? POINTER_AWAY : input->moveX || input->moveY || input->tap ? POINTER_USED : s->pointer;
	bool const touching = input->touching || input->tap;
	int const x = input->touching ? input->touchX : s->pointerX / 256, y = input->touching ? input->touchY : s->pointerY / 256;
	if (touching != (s->touching != 0)) {
		phonePost(vm, touching ? EVENT_TOUCH : EVENT_LIFT, touching ? x : s->touchX, touching ? y : s->touchY);
	} else if (touching && (x != s->touchX || y != s->touchY)) {
		phonePost(vm, EVENT_DRAG, x, y);
	}
	s->touching = touching;
	if (touching) {
		s->touchX = x;
		s->touchY = y;
	}
	for (int i = 0; i < TYPED && input->typed[i]; i++) {
		phonePost(vm, EVENT_TYPED, input->typed[i], 0);
	}
	for (int i = 0; i < 3; i++) {
		s->tilt[i] = input->tilt[i] + (i == 2 ? GRAVITY : 0);
	}
	s->vibrate -= s->vibrate > 0;
	vmFrame(vm, budget);
	soundFrame(phone);
	if (s->answerIn && !--s->answerIn) {
		s->unheeded = s->before != screenSum(s) ? 0 : s->unheeded < UNHEEDED_MANY ? s->unheeded + 1 : s->unheeded;
	}
}

// --- arq/Phone

// Until unpark, or for ms milliseconds when that isn't 0. One thread at a time.
NATIVE(phonePark) {
	struct PhoneState* const s = phoneOf(vm)->state;
	if (s->permit) {
		s->permit = 0;
		return NATIVE_OK;
	}
	struct Thread* const t = currentThread(vm);
	int64_t const ms = slot64(args);
	t->state = THREAD_PARKED;
	t->on = 0;
	t->wakeAt = ms > 0 ? now(vm) + (ms < 1 << 30 ? ms : 1 << 30) * TICKS_PER_MS : 0;
	s->parked = vm->s->current + 1;
	return NATIVE_SWITCH;
}
NATIVE(phoneUnpark) { (void) args; unpark(vm); return NATIVE_OK; }

// The next event into an int[3], its type the result
NATIVE(phoneEvent) {
	struct PhoneState* const s = phoneOf(vm)->state;
	uint32_t length = 0;
	NOT_NULL(args[0]);
	uint8_t* const into = arrayData(vm, REF(0), &length);
	args[0] = EVENT_NONE;
	if (s->eventCount && length >= 3) {
		struct PhoneEvent const e = s->events[s->eventAt % EVENTS];
		s->eventAt = (s->eventAt + 1) % EVENTS;
		s->eventCount--;
		memcpy(into, &e, sizeof(e));
		args[0] = e.type;
	}
	return NATIVE_OK;
}

// Where the method that called the library's was called from
NATIVE(phoneCaller) {
	const int32_t* const stack = stackOf(vm, vm->s->current);
	int32_t const f = stack[currentThread(vm)->frame + FRAME_PREVIOUS];
	args[0] = f < 0 ? -1 : (int32_t) ((uint32_t) stack[f + FRAME_METHOD] << 16 ^ (uint32_t) stack[f + FRAME_PC]);
	return NATIVE_OK;
}

// Whether the screen is all one color
NATIVE(phoneBlank) {
	const struct PhoneState* const s = phoneOf(vm)->state;
	int const count = s->width * s->height;
	int i = 1;
	while (i < count && s->screen[i] == s->screen[0]) {
		i++;
	}
	args[0] = i >= count;
	return NATIVE_OK;
}

NATIVE(phoneWidth) { args[0] = phoneOf(vm)->state->width; return NATIVE_OK; }
NATIVE(phoneHeight) { args[0] = phoneOf(vm)->state->height; return NATIVE_OK; }
NATIVE(phoneLayout) { args[0] = (int32_t) ((uint32_t) phoneOf(vm)->state->layout % KEY_LAYOUTS); return NATIVE_OK; }
NATIVE(phoneKeys) { args[0] = (int32_t) phoneOf(vm)->state->keys; return NATIVE_OK; }
NATIVE(phoneVibrate) {
	int const ms = args[0];
	phoneOf(vm)->state->vibrate = ms > 0 ? (ms < 300000 ? ms : 300000) * 60 / 1000 + 1 : 0;
	return NATIVE_OK;
}
NATIVE(phoneTyping) { phoneOf(vm)->state->typing = args[0]; return NATIVE_OK; }
NATIVE(phoneLight) { phoneOf(vm)->state->light = args[0]; return NATIVE_OK; }

NATIVE(phoneTilt) {
	const struct PhoneState* const s = phoneOf(vm)->state;
	uint32_t length = 0;
	uint8_t* const into = args[0] ? arrayData(vm, REF(0), &length) : NULL;
	if (into && length >= 3) {
		memcpy(into, s->tilt, sizeof(s->tilt));
	}
	args[0] = s->sensor != 0;
	return NATIVE_OK;
}
NATIVE(phoneSensing) { phoneOf(vm)->state->sensing = args[0]; return NATIVE_OK; }

NATIVE(phoneAttribute) {
	NOT_NULL(args[0]);
	char name[256], value[4096];
	stringText(vm, REF(0), name, sizeof(name));
	args[0] = 0;
	if (packageAttribute(phoneOf(vm)->package, name, value, sizeof(value))) {
		args[0] = (int32_t) newStringUtf(vm, value);
		return args[0] ? NATIVE_OK : NATIVE_THROW;
	}
	if (!phoneOf(vm)->package->descriptor && phoneOf(vm)->missed < 8 && strncmp(name, "MIDlet-", 7)) {
		// Some games can't go on without one that only their .jad had
		phoneOf(vm)->missed++;
		vmLog(vm, "the game asked for its attribute %s, which its .jar doesn't have: it may need its .jad", name);
	}
	return NATIVE_OK;
}

const struct NativeName phoneNatives[] = {
	{ "arq/Phone.park(J)V", phonePark },
	{ "arq/Phone.unpark()V", phoneUnpark },
	{ "arq/Phone.event([I)I", phoneEvent },
	{ "arq/Phone.caller()I", phoneCaller },
	{ "arq/Phone.blank()Z", phoneBlank },
	{ "arq/Phone.width()I", phoneWidth },
	{ "arq/Phone.height()I", phoneHeight },
	{ "arq/Phone.keys()I", phoneKeys },
	{ "arq/Phone.layout()I", phoneLayout },
	{ "arq/Phone.vibrate(I)V", phoneVibrate },
	{ "arq/Phone.light(I)V", phoneLight },
	{ "arq/Phone.typing(Z)V", phoneTyping },
	{ "arq/Phone.tilt([I)Z", phoneTilt },
	{ "arq/Phone.sensing(Z)V", phoneSensing },
	{ "arq/Phone.attribute(Ljava/lang/String;)Ljava/lang/String;", phoneAttribute },
	{ NULL, NULL },
};

// --- Starting

static bool findFields(struct Phone* phone) {
	const struct Class* const g = findClass(phone->vm, "javax/microedition/lcdui/Graphics");
	struct { uint32_t* to; const char* name; const char* desc; } const fields[] = {
		{ &phone->graphics.pixels, "pixels", "[I" }, { &phone->graphics.width, "width", "I" }, { &phone->graphics.height, "height", "I" },
		{ &phone->graphics.x0, "x0", "I" }, { &phone->graphics.y0, "y0", "I" }, { &phone->graphics.x1, "x1", "I" },
		{ &phone->graphics.y1, "y1", "I" }, { &phone->graphics.tx, "tx", "I" }, { &phone->graphics.ty, "ty", "I" },
		{ &phone->graphics.color, "color", "I" }, { &phone->graphics.dotted, "dotted", "I" },
	};
	for (size_t i = 0; g && i < sizeof(fields) / sizeof(*fields); i++) {
		const char* const name = findSymbol(phone->vm, fields[i].name, strlen(fields[i].name));
		const char* const desc = findSymbol(phone->vm, fields[i].desc, strlen(fields[i].desc));
		const struct Field* const f = name && desc ? findField(g, name, desc) : NULL;
		if (!f) {
			return false;
		}
		*fields[i].to = f->at;
	}
	return g != NULL;
}

struct Phone* phoneOpen(const struct PhoneConfig* config, char* error, size_t errorSize) {
	struct Phone* const phone = calloc(1, sizeof(*phone));
	snprintf(error, errorSize, "out of memory");
	if (!phone) {
		return NULL;
	}
	picturesHold(true);
	// A phone game's MIDlet, or a program with a main (which is how the tests run)
	char main[256];
	if (packageAttribute(config->package, "MIDlet-1", main, sizeof(main)) || !packageAttribute(config->package, "Main-Class", main, sizeof(main))) {
		snprintf(main, sizeof(main), "javax/microedition/midlet/Runner");
	}
	for (char* c = main; *c; c++) {
		*c = *c == '.' ? '/' : *c;
	}
	static const struct NativeName* const natives[] = { phoneNatives, graphicsNatives, storeNatives, filesNatives, soundNatives, nokiaNatives, renderNatives, NULL };
	static const char* const solid[] = { "javax/microedition/m3g/Graphics3D", "com/mascotcapsule/micro3d/v3/Graphics3D", NULL };
	static const char* const files[] = { "javax/microedition/io/file/FileConnection", "javax/microedition/io/file/FileSystemRegistry", NULL };
	// (Other makers' phones had Nokia's, but not these)
	static const char* const nokia[] = { "com/nokia/mid/", NULL };
	static const char* const rivals[] = { "com/siemens/", "com/motorola/", "mmpp/", NULL };
	size_t const own = sizeof(struct PhoneState) + (size_t) config->width * (size_t) config->height * sizeof(uint32_t);
	struct VmConfig const vm = { .jar = config->package->jar, .jarSize = config->package->jarSize, .heapSize = config->heapSize << (config->width * config->height >= 320 * 480),
		.startMs = config->startMs, .main = main, .natives = natives, .askedFor = solid, .ofMaker = nokia, .rivals = rivals, .user = phone, .print = config->print, .log = config->log,
		.printUser = config->user, .deviceSize = own, .moreFor = files, .moreSize = FILES_SIZE };
	soundTables();
	phone->package = config->package;
	phone->fonts = fontsOpen(config->width, config->height);
	phone->vm = phone->fonts ? vmOpen(&vm, error, errorSize) : NULL;
	if (!phone->vm || !findFields(phone)) {
		phoneClose(phone);
		return NULL;
	}
	phone->state = phone->vm->device;
	phone->files = phone->vm->deviceSize > own ? (uint8_t*) phone->state + own : NULL;
	phone->state->width = phone->width = config->width;
	phone->state->height = phone->height = config->height;
	phone->state->layout = phone->layout = (int) config->layout;
	phone->state->sensor = !config->noSensor;
	phone->state->tilt[2] = GRAVITY;
	return phone;
}

bool phoneLoad(struct Phone* phone, const void* data, size_t size) {
	if (!vmLoad(phone->vm, data, size)) {
		return false;
	}
	// (The rest is safe whatever it says)
	struct PhoneState* const s = phone->state;
	s->width = phone->width;
	s->height = phone->height;
	s->layout = phone->layout;
	s->eventAt %= EVENTS;
	s->eventCount = s->eventCount < EVENTS ? s->eventCount : EVENTS;
	return true;
}

bool phoneReset(struct Phone* phone, const struct PhoneConfig* config) {
	char error[256];
	size_t const size = vmStateSize(phone->vm);
	uint8_t* const state = malloc(size);
	uint8_t* const store = malloc(STORE_SIZE + FILES_SIZE);
	struct Phone* const again = state && store ? phoneOpen(config, error, sizeof(error)) : NULL;
	bool good = again && vmStateSize(again->vm) == size;
	if (good) {
		vmSave(again->vm, state);
		memcpy(store, phone->state->store, STORE_SIZE);
		if (phone->files) {
			memcpy(store + STORE_SIZE, phone->files, FILES_SIZE);
		}
		good = phoneLoad(phone, state, size);
		memcpy(phone->state->store, store, STORE_SIZE);
		if (phone->files) {
			memcpy(phone->files, store + STORE_SIZE, FILES_SIZE);
		}
	}
	phoneClose(again);
	free(store);
	free(state);
	return good;
}

void phoneClose(struct Phone* phone) {
	if (phone) {
		picturesHold(false);
		vmClose(phone->vm);
		fontsClose(phone->fonts);
		free(phone);
	}
}
