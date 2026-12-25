/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ARQ_J2ME_PHONE_H
#define ARQ_J2ME_PHONE_H

// The phone around the Java machine: its screen, keys, record stores and sound. The class library
// (src/lib) calls its native methods. What changes is in struct PhoneState, a part of the machine's block, so
// it's in the save states too and has no pointers.

#include "phone/package.h"
#include "vm/vm.h"

enum PhoneKey {
	KEY_0, KEY_9 = 9, KEY_STAR, KEY_POUND, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_FIRE, KEY_SOFT_LEFT, KEY_SOFT_RIGHT, KEY_CLEAR,
	PHONE_KEYS,
};

// Whose phones' key codes: arq/Phone's CODES
enum KeyLayout { LAYOUT_COMMON, LAYOUT_SIEMENS, LAYOUT_MOTOROLA, KEY_LAYOUTS };

enum { STORE_SIZE = 256 << 10, EVENTS = 64, TYPED = 8 };

struct PhoneInput {
	uint32_t keys;              // held, a bit for each PhoneKey
	bool touching;
	int touchX, touchY;         // on the screen, in its dots
	uint16_t typed[TYPED];      // characters from a keyboard, 0 after the last
};

struct PhoneEvent { int32_t type, a, b; };   // (types as src/lib's arq/Phone has them)

struct PhoneState {
	int32_t width, height, layout;
	int32_t permit, parked;     // for the thread that waits for events: one is there; its number from 1, 0 for none
	uint32_t eventAt, eventCount;
	struct PhoneEvent events[EVENTS];
	uint32_t keys;
	int32_t repeatKey, repeatIn;
	int32_t touching, touchX, touchY;
	int32_t vibrate;            // frames left
	int32_t light;
	uint32_t storeChanges;
	int32_t started;            // the first frame has begun, and the save file been looked at
	uint8_t store[STORE_SIZE];
	uint32_t screen[];          // width * height, 0x00RRGGBB
};

struct PhoneConfig {
	const struct Package* package;
	int width, height;
	enum KeyLayout layout;
	uint32_t heapSize;
	int64_t startMs;
	void* user;
	void (*print)(void* user, const char* text, size_t length);
	void (*log)(void* user, const char* text);
};

struct Fonts;
struct Phone {
	struct Vm* vm;
	struct PhoneState* state;
	const struct Package* package;
	struct Fonts* fonts;
	int width, height, layout;
	// Where the fields of the library's classes that C reads are
	struct { uint32_t pixels, width, height, x0, y0, x1, y1, tx, ty, color, dotted; } graphics;
};

// NULL, with why in error, when the game can't start. The package is the caller's, kept until phoneClose.
struct Phone* phoneOpen(const struct PhoneConfig* config, char* error, size_t errorSize);
void phoneClose(struct Phone* phone);
void phoneFrame(struct Phone* phone, const struct PhoneInput* input, int32_t budget);
// A state (vmSave's) into it, false when it isn't this game's on this phone
bool phoneLoad(struct Phone* phone, const void* data, size_t size);
// Turned off and on. What's in the record stores stays, and everything where it is. False when there's no memory for it.
bool phoneReset(struct Phone* phone, const struct PhoneConfig* config);

// --- Between the phone's own files

static inline struct Phone* phoneOf(const struct Vm* vm) { return vm->user; }

extern const struct NativeName phoneNatives[], graphicsNatives[], storeNatives[];

// The record stores' memory (store.c): made good when it isn't what the phone wrote
void storeCheck(uint8_t* store);

// Text (fonts.c). A font is its number: Font's style | size | face.
struct Glyph { int16_t x, y, w, h, advance; const uint8_t* alpha; };   // x and y from the pen, on the baseline
struct Fonts* fontsOpen(int width, int height);
void fontsClose(struct Fonts* fonts);
const struct Glyph* fontGlyph(struct Fonts* fonts, int font, unsigned code);
int fontHeight(struct Fonts* fonts, int font);
int fontBaseline(struct Fonts* fonts, int font);

// Pictures (png.c): malloc'ed pixels as 0xAARRGGBB, NULL when it can't be read
uint32_t* readPng(const uint8_t* data, size_t size, int* width, int* height, bool* alpha);

#endif
