/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "libretro.h"
#include "files.h"
#include "options.h"
#include "osk.h"
#include "stickdpad.h"
#include "phone/phone.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static retro_environment_t environ_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static retro_log_printf_t logger;

enum { WIDEST = 800, TALLEST = 800, HEAP_SIZE = 16 << 20 };

static struct Package package;
static struct Phone* phone;
static retro_set_rumble_state_t rumbler;
static bool rumbles, rumbling;
enum { TILT_NONE, TILT_STICK, TILT_SENSOR, TILT_BOTH };
static int tiltWith;
static struct retro_sensor_interface sensors;
static bool sensorOn, sensing;
static int width = 240, height = 320, budget;
static enum KeyLayout layout;
static bool arrowsAreNumbers, leftStick, speaker;
enum { WITH_AUTO, WITH_POINTER, WITHOUT_POINTER };
static int pointerWith;
static enum Touch touch;   // what the game has for it
static int keyboardButton = -1;   // opens the one on the screen, -1 for none

// --- The options

#define SIZE(w, h) { #w "x" #h, #w " x " #h }

static struct retro_core_option_v2_definition optionDefinitions[] = {
	{ "arq_j2me_screen", "Screen Size", NULL,
		"The phone's screen, in dots. Games were made for one size, or came in a version for each. Auto finds a game's by trying it out for a moment. Applies when a game is loaded.",
		NULL, "system", { { "auto", "Auto" }, SIZE(96, 65), SIZE(101, 80), SIZE(120, 160), SIZE(128, 128), SIZE(128, 160), SIZE(130, 130), SIZE(132, 176), SIZE(176, 208),
			SIZE(176, 220), SIZE(220, 176), SIZE(208, 208), SIZE(208, 320), SIZE(240, 320), SIZE(320, 240), SIZE(240, 400), SIZE(400, 240), SIZE(320, 480),
			SIZE(480, 320), SIZE(360, 640), SIZE(640, 360), SIZE(480, 800), SIZE(800, 480),
			{ NULL, NULL } }, "auto" },
	{ "arq_j2me_speed", "Phone Speed", NULL,
		"How much work the phone does in a frame. Games that run as fast as they can want a slower one, and heavy games a faster one.",
		NULL, "system", { { "50", "Slow" }, { "100", "Normal" }, { "200", "Fast" }, { "400", "Fastest" }, { NULL, NULL } }, "100" },
	{ "arq_j2me_speaker", "Sound From", NULL,
		"The Phone's Speaker is thin and in one piece, as from the small speaker on the back of a phone of 2005. Clean is all of the sound, as from headphones.",
		NULL, "audio", { { "clean", "Clean" }, { "speaker", "The Phone's Speaker" }, { NULL, NULL } }, "clean" },
	{ "arq_j2me_keys", "Phone's Key Codes", NULL,
		"Which maker's phones the arrows, fire and soft keys are like. Auto finds out which a game answers to. Applies when a game is loaded.",
		NULL, "input", { { "auto", "Auto" }, { "nokia", "Nokia and Most Others" }, { "siemens", "Siemens" }, { "motorola", "Motorola" }, { "lg", "LG" }, { NULL, NULL } }, "auto" },
	{ "arq_j2me_rumble", "Rumble", NULL,
		"Whether the pad rumbles when the phone would vibrate.",
		NULL, "input", { { "enabled", "On" }, { "disabled", "Off" }, { NULL, NULL } }, "enabled" },
	{ "arq_j2me_osk", "On-Screen Keyboard", NULL,
		"The button that opens the phone's keys over the picture, with letters too where there's something to write. Select closes it as well. "
		"Each stick moves over half of it and L2 and R2 press, or the D-pad and A. X deletes. On a touch screen, touch the keys. "
		"Off: R3 is the phone's Clear key.",
		NULL, "input", { { "r3", "R3" }, { "l3", "L3" }, { "select", "Select" }, { "disabled", "Off" }, { NULL, NULL } }, "r3" },
	{ "arq_j2me_osk_thumbs", "Two-Thumb Typing", NULL,
		"How two thumbs type on the on-screen keyboard. Buttons, for a controller without sticks: the D-pad moves over the "
		"left half and A, B, X and Y over the right, and L and R type.",
		NULL, "input", { { "sticks", "Sticks" }, { "buttons", "Buttons" }, { NULL, NULL } }, "sticks" },
	{ "arq_j2me_osk_type", "Keyboard Typing Buttons", NULL,
		"Which buttons press the highlighted keys of the on-screen keyboard. Auto: L2 and R2 with sticks, L and R when two thumbs type on the buttons.",
		NULL, "input", { { "auto", "Auto" }, { "l_r", "L and R" }, { "l2_r2", "L2 and R2" }, { NULL, NULL } }, "auto" },
	{ "arq_j2me_osk_opacity", "Keyboard Opacity", NULL, "How much of the picture the on-screen keyboard's keys hide.",
		NULL, "input", { OSK_OPACITY_VALUES, { NULL, NULL } }, "50" },
	{ "arq_j2me_osk_place", "Keyboard Position", NULL,
		"Where the on-screen keyboard is. Top: for games that show what's typed at the bottom.",
		NULL, "input", { { "bottom", "Bottom" }, { "top", "Top" }, { NULL, NULL } }, "bottom" },
	{ "arq_j2me_arrows", "Directions Press", NULL,
		"What the pad's directions press. Some games only read the number keys.",
		NULL, "input", { { "arrows", "Arrow Keys" }, { "numbers", "2, 4, 6 and 8" }, { NULL, NULL } }, "arrows" },
	{ "arq_j2me_left_stick_dpad", "Left Stick as D-Pad", NULL,
		"The left stick presses the D-pad too. Off: the game ignores the left stick.",
		NULL, "input", { { "enabled", "On" }, { "disabled", "Off" }, { NULL, NULL } }, "enabled" },
	{ "arq_j2me_pointer", "Touch Pointer", NULL,
		"A pointer for touch games, for those without a touch screen. The right stick moves it and R2 touches. "
		"In a game that's only played by touch, the D-pad and left stick move it too, and A touches. "
		"Auto: in those, in touch games for a big screen once the right stick is moved, and in any touch game while it ignores the keys.",
		NULL, "input", { { "auto", "Auto" }, { "enabled", "On" }, { "disabled", "Off" }, { NULL, NULL } }, "auto" },
	{ "arq_j2me_tilt", "Tilt the Phone With", NULL,
		"For games that are played by tilting the phone. The right stick then tilts it, or the device's own motion sensor when it has one and the stick is let go. "
		"With Nothing, the phone has no sensor, and such games go by their keys if they can. That applies when a game is loaded.",
		NULL, "input", { { "both", "Right Stick or Motion Sensor" }, { "stick", "Right Stick" }, { "sensor", "Motion Sensor" }, { "nothing", "Nothing" }, { NULL, NULL } }, "both" },
	{ NULL, NULL, NULL, NULL, NULL, NULL, { { NULL, NULL } }, NULL },
};

static struct retro_core_option_v2_category categories[] = {
	{ "system", "System", "The phone." },
	{ "audio", "Audio", "How the phone sounds." },
	{ "input", "Input", "The phone's keys." },
	{ NULL, NULL, NULL },
};
static struct retro_core_options_v2 options = { categories, optionDefinitions };

static void readOptions(void) {
	optionsRefresh(environ_cb);
	static const struct OptionChoice speeds[] = { { "50", 50 }, { "100", 100 }, { "200", 200 }, { "400", 400 } };
	budget = 4000 * optionChoice(environ_cb, "arq_j2me_speed", speeds, sizeof(speeds) / sizeof(*speeds), 100);
	static const struct OptionChoice arrows[] = { { "arrows", 0 }, { "numbers", 1 } };
	static const struct OptionChoice from[] = { { "clean", 0 }, { "speaker", 1 } };
	speaker = optionChoice(environ_cb, "arq_j2me_speaker", from, sizeof(from) / sizeof(*from), 0);
	static const struct OptionChoice whether[] = { { "enabled", 1 }, { "disabled", 0 } };
	rumbles = optionChoice(environ_cb, "arq_j2me_rumble", whether, sizeof(whether) / sizeof(*whether), 1);
	leftStick = optionChoice(environ_cb, "arq_j2me_left_stick_dpad", whether, sizeof(whether) / sizeof(*whether), 1);
	static const struct OptionChoice tilts[] = { { "both", TILT_BOTH }, { "stick", TILT_STICK }, { "sensor", TILT_SENSOR }, { "nothing", TILT_NONE } };
	tiltWith = optionChoice(environ_cb, "arq_j2me_tilt", tilts, sizeof(tilts) / sizeof(*tilts), TILT_BOTH);
	static const struct OptionChoice pointers[] = { { "auto", WITH_AUTO }, { "enabled", WITH_POINTER }, { "disabled", WITHOUT_POINTER } };
	pointerWith = optionChoice(environ_cb, "arq_j2me_pointer", pointers, sizeof(pointers) / sizeof(*pointers), WITH_AUTO);
	static const struct OptionChoice openers[] = { { "r3", RETRO_DEVICE_ID_JOYPAD_R3 }, { "l3", RETRO_DEVICE_ID_JOYPAD_L3 },
		{ "select", RETRO_DEVICE_ID_JOYPAD_SELECT }, { "disabled", -1 } };
	keyboardButton = optionChoice(environ_cb, "arq_j2me_osk", openers, sizeof(openers) / sizeof(*openers), RETRO_DEVICE_ID_JOYPAD_R3);
	static const struct OptionChoice thumbs[] = { { "sticks", 0 }, { "buttons", 1 } };
	oskPadThumbs(optionChoice(environ_cb, "arq_j2me_osk_thumbs", thumbs, sizeof(thumbs) / sizeof(*thumbs), 0));
	static const struct OptionChoice types[] = { { "auto", OSK_TYPE_AUTO }, { "l_r", OSK_TYPE_L_R }, { "l2_r2", OSK_TYPE_L2_R2 } };
	oskTypeWith((enum OskType) optionChoice(environ_cb, "arq_j2me_osk_type", types, sizeof(types) / sizeof(*types), OSK_TYPE_AUTO));
	static const struct OptionChoice opacities[] = { { "10", 10 }, { "20", 20 }, { "30", 30 }, { "40", 40 }, { "50", 50 },
		{ "60", 60 }, { "70", 70 }, { "80", 80 }, { "90", 90 }, { "100", 100 } };
	oskOpacity((unsigned) optionChoice(environ_cb, "arq_j2me_osk_opacity", opacities, sizeof(opacities) / sizeof(*opacities), 50));
	static const struct OptionChoice places[] = { { "bottom", 0 }, { "top", 1 } };
	oskAtTop(optionChoice(environ_cb, "arq_j2me_osk_place", places, sizeof(places) / sizeof(*places), 0));
	arrowsAreNumbers = optionChoice(environ_cb, "arq_j2me_arrows", arrows, sizeof(arrows) / sizeof(*arrows), 0);
}

// --- The keys

static const struct { unsigned button; enum PhoneKey key; const char* name; } buttons[] = {
	{ RETRO_DEVICE_ID_JOYPAD_UP, KEY_UP, "Up" }, { RETRO_DEVICE_ID_JOYPAD_DOWN, KEY_DOWN, "Down" },
	{ RETRO_DEVICE_ID_JOYPAD_LEFT, KEY_LEFT, "Left" }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, KEY_RIGHT, "Right" },
	{ RETRO_DEVICE_ID_JOYPAD_A, KEY_FIRE, "Fire" }, { RETRO_DEVICE_ID_JOYPAD_B, KEY_0, "0" },
	{ RETRO_DEVICE_ID_JOYPAD_Y, KEY_STAR, "*" }, { RETRO_DEVICE_ID_JOYPAD_X, KEY_POUND, "#" },
	{ RETRO_DEVICE_ID_JOYPAD_L, KEY_0 + 1, "1" }, { RETRO_DEVICE_ID_JOYPAD_R, KEY_0 + 3, "3" },
	{ RETRO_DEVICE_ID_JOYPAD_L2, KEY_0 + 7, "7" }, { RETRO_DEVICE_ID_JOYPAD_R2, KEY_0 + 9, "9" },
	{ RETRO_DEVICE_ID_JOYPAD_L3, KEY_0 + 5, "5" }, { RETRO_DEVICE_ID_JOYPAD_R3, KEY_CLEAR, "Clear" },
	{ RETRO_DEVICE_ID_JOYPAD_START, KEY_SOFT_LEFT, "Left Soft Key" }, { RETRO_DEVICE_ID_JOYPAD_SELECT, KEY_SOFT_RIGHT, "Right Soft Key" },
};
enum { BUTTONS = sizeof(buttons) / sizeof(*buttons) };

// Whether the keys pressed lately did nothing, as in a menu that waits for a touch
static bool unheeded(void) { return !sensing && phone && phone->state->unheeded >= UNHEEDED_MANY; }

// Whether there's a pointer, which the right stick then moves. Some games only go by touch on a phone that has it, as those
// with a screen this big do (Canvas.java), and have keys for the others
static bool pointing(void) {
	return pointerWith == WITH_POINTER || (pointerWith == WITH_AUTO && (touch == TOUCH_ONLY || (touch == TOUCH_TOO && (width >= 400 || height >= 400 || unheeded()))));
}

// And whether it's on the screen: only once it's been moved, in a game that may do without
static bool pointerShown(void) {
	int const used = phone->state->pointer;
	return pointing() && (used == POINTER_USED || (used == POINTER_NEW && (touch == TOUCH_ONLY || pointerWith == WITH_POINTER || unheeded())));
}

// Whether the right stick tilts the phone now, rather than press its keys
static bool stickTilts(void) { return sensing && tiltWith & TILT_STICK && !pointing(); }

static bool touches(unsigned button) {
	return pointing() && ((button == RETRO_DEVICE_ID_JOYPAD_R2 && (touch == TOUCH_ONLY || pointerShown())) || (touch == TOUCH_ONLY && button == RETRO_DEVICE_ID_JOYPAD_A));
}
static bool points(unsigned button) { return pointing() && touch == TOUCH_ONLY && button >= RETRO_DEVICE_ID_JOYPAD_UP && button <= RETRO_DEVICE_ID_JOYPAD_RIGHT; }

static void describeInput(void) {
	static struct retro_input_descriptor names[BUTTONS + 5];
	size_t n = 0;
	for (; n < BUTTONS; n++) {
		names[n] = (struct retro_input_descriptor) { 0, RETRO_DEVICE_JOYPAD, 0, buttons[n].button,
			(int) buttons[n].button == keyboardButton ? "On-Screen Keyboard" : touches(buttons[n].button) ? "Touch" : pointing() && buttons[n].button == RETRO_DEVICE_ID_JOYPAD_R2 ? "9, Touch with the Pointer" : buttons[n].name };
	}
	if (leftStick) {
		names[n++] = (struct retro_input_descriptor) { 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, "Left / Right" };
		names[n++] = (struct retro_input_descriptor) { 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, "Up / Down" };
	}
	names[n++] = (struct retro_input_descriptor) { 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, stickTilts() ? "Tilt Left / Right" : pointing() ? "Pointer Left / Right" : "4 / 6" };
	names[n++] = (struct retro_input_descriptor) { 0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, stickTilts() ? "Tilt Up / Down" : pointing() ? "Pointer Up / Down" : "2 / 8" };
	names[n] = (struct retro_input_descriptor) { 0 };
	environ_cb(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS, names);
}

// The directions' keys: the arrows, or 2, 4, 6 and 8
static uint32_t direction(enum PhoneKey arrow, bool numbers) {
	static const uint8_t number[4] = { 2, 8, 4, 6 };
	return 1u << (numbers ? number[arrow - KEY_UP] : arrow);
}

// What a stick presses, from the directions it's held in (stickdpad.h)
static uint32_t stick(unsigned held, bool numbers) {
	return (held >> RETRO_DEVICE_ID_JOYPAD_LEFT & 1 ? direction(KEY_LEFT, numbers) : 0) | (held >> RETRO_DEVICE_ID_JOYPAD_RIGHT & 1 ? direction(KEY_RIGHT, numbers) : 0) |
		(held >> RETRO_DEVICE_ID_JOYPAD_UP & 1 ? direction(KEY_UP, numbers) : 0) | (held >> RETRO_DEVICE_ID_JOYPAD_DOWN & 1 ? direction(KEY_DOWN, numbers) : 0);
}

// What's typed on a keyboard since the last frame, for text fields
static uint16_t typed[TYPED];
static int typedCount;
static uint32_t typedKeys;   // and the keys that aren't letters, held on it
static uint32_t told[(RETROK_LAST + 31) / 32];   // the keys down that the frontend has told of itself

static const struct { unsigned code; enum PhoneKey key; } typedOthers[] = { { RETROK_UP, KEY_UP }, { RETROK_DOWN, KEY_DOWN },
	{ RETROK_LEFT, KEY_LEFT }, { RETROK_RIGHT, KEY_RIGHT }, { RETROK_F1, KEY_SOFT_LEFT }, { RETROK_F4, KEY_SOFT_RIGHT } };

static void RETRO_CALLCONV keyboard(bool down, unsigned code, uint32_t character, uint16_t modifiers) {
	(void) modifiers;
	if (code < RETROK_LAST) {
		told[code / 32] = down ? told[code / 32] | 1u << code % 32 : told[code / 32] & ~(1u << code % 32);
	}
	for (size_t i = 0; i < sizeof(typedOthers) / sizeof(*typedOthers); i++) {
		if (typedOthers[i].code == code) {
			typedKeys = down ? typedKeys | 1u << typedOthers[i].key : typedKeys & ~(1u << typedOthers[i].key);
			return;
		}
	}
	uint32_t const c = code == RETROK_BACKSPACE ? '\b' : code == RETROK_RETURN || code == RETROK_KP_ENTER ? '\n' : character;
	if (down && typedCount < TYPED && (c == '\b' || c == '\n' || (c >= ' ' && c != 0x7F && c < 0xD800))) {
		typed[typedCount++] = (uint16_t) c;
	}
}

// A frontend that gives a core the keyboard takes it from the buttons, so it's asked for only while there's something
// to type into
static void askForKeyboard(bool now) {
	static bool asked;
	if (now != asked) {
		struct retro_keyboard_callback callback = { now ? keyboard : NULL };
		asked = now;
		typedCount = 0;
		typedKeys = 0;
		memset(told, 0, sizeof(told));
		environ_cb(RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK, &callback);
	}
}

// --- The keyboard on the screen (Arqulators' osk.h): the phone's keys, and letters while there's something to write

enum { OSK_KEY, OSK_LETTER, OSK_SHIFT };
#define KEY(label, row, x, width, key) { label, row, x, width, OSK_KEY, key }
// (A character, and the one it is with Shift)
#define LETTER(label, row, x, c, shifted) { label, row, x, 2, OSK_LETTER, (c) | (uint32_t) (shifted) << 16 }
#define ABC(label, row, x) LETTER(label, row, x, label[0] + 'a' - 'A', label[0])

static const struct OskKey phoneKeys[] = {
	KEY("1", 0, 0, 2, KEY_0 + 1), KEY("2", 0, 2, 2, KEY_0 + 2), KEY("3", 0, 4, 2, KEY_0 + 3),
	KEY("L SOFT", 0, 7, 2, KEY_SOFT_LEFT), KEY("^", 0, 9, 2, KEY_UP), KEY("R SOFT", 0, 11, 2, KEY_SOFT_RIGHT),
	KEY("4", 1, 0, 2, KEY_0 + 4), KEY("5", 1, 2, 2, KEY_0 + 5), KEY("6", 1, 4, 2, KEY_0 + 6),
	KEY("{", 1, 7, 2, KEY_LEFT), KEY("OK", 1, 9, 2, KEY_FIRE), KEY("}", 1, 11, 2, KEY_RIGHT),
	KEY("7", 2, 0, 2, KEY_0 + 7), KEY("8", 2, 2, 2, KEY_0 + 8), KEY("9", 2, 4, 2, KEY_0 + 9),
	KEY("~", 2, 9, 2, KEY_DOWN), KEY("CLR", 2, 11, 2, KEY_CLEAR),
	KEY("*", 3, 0, 2, KEY_STAR), KEY("0", 3, 2, 2, KEY_0), KEY("#", 3, 4, 2, KEY_POUND),
};
static const struct OskKey letterKeys[] = {
	LETTER("1\n!", 0, 0, '1', '!'), LETTER("2\n@", 0, 2, '2', '@'), LETTER("3\n#", 0, 4, '3', '#'), LETTER("4\n$", 0, 6, '4', '$'), LETTER("5\n%", 0, 8, '5', '%'),
	LETTER("6\n/", 0, 10, '6', '/'), LETTER("7\n&", 0, 12, '7', '&'), LETTER("8\n*", 0, 14, '8', '*'), LETTER("9\n(", 0, 16, '9', '('), LETTER("0\n)", 0, 18, '0', ')'),
	ABC("Q", 1, 0), ABC("W", 1, 2), ABC("E", 1, 4), ABC("R", 1, 6), ABC("T", 1, 8), ABC("Y", 1, 10), ABC("U", 1, 12), ABC("I", 1, 14), ABC("O", 1, 16), ABC("P", 1, 18),
	ABC("A", 2, 0), ABC("S", 2, 2), ABC("D", 2, 4), ABC("F", 2, 6), ABC("G", 2, 8), ABC("H", 2, 10), ABC("J", 2, 12), ABC("K", 2, 14), ABC("L", 2, 16),
	LETTER("DEL", 2, 18, '\b', '\b'),
	{ "SHF\n\1", 3, 0, 2, OSK_SHIFT, 0 }, ABC("Z", 3, 2), ABC("X", 3, 4), ABC("C", 3, 6), ABC("V", 3, 8), ABC("B", 3, 10), ABC("N", 3, 12), ABC("M", 3, 14),
	LETTER(",\n;", 3, 16, ',', ';'), LETTER(".\n:", 3, 18, '.', ':'),
	KEY("L SOFT", 4, 0, 3, KEY_SOFT_LEFT), LETTER("-\n_", 4, 3, '-', '_'), { "SPACE", 4, 5, 5, OSK_LETTER, ' ' | ' ' << 16 },
	LETTER("'\n\"", 4, 10, '\'', '"'), LETTER("?\n+", 4, 12, '?', '+'), { "ENTER", 4, 14, 3, OSK_LETTER, '\n' | '\n' << 16 }, KEY("R SOFT", 4, 17, 3, KEY_SOFT_RIGHT),
};
enum { LETTER_KEYS = sizeof(letterKeys) / sizeof(*letterKeys) };
_Static_assert(LETTER_KEYS <= 64, "a bit for each");

// The letters held last frame, a bit for each of letterKeys, and the frames to a held DEL's next
static struct { uint64_t held; uint8_t repeat; } letters;
enum { LETTERS_SIZE = 9, DELETE_DELAY = 24, DELETE_RATE = 4 };

static void useKeyboard(void) {
	static const struct OskPage phonePage = { "PHONE", phoneKeys, sizeof(phoneKeys) / sizeof(*phoneKeys), "CLR", "OK" };
	static const struct OskPage letterPage = { "LETTERS", letterKeys, LETTER_KEYS, "DEL", "ENTER" };
	static const struct OskPage* const all[] = { &letterPage, &phonePage };
	bool const writing = phone->state->typing;
	oskUse(writing ? all : all + 1, keyboardButton < 0 ? 0 : writing ? 2 : 1);
}

static uint32_t shownKeys;
static uint64_t shownLetters;
static void pressShown(const struct OskKey* key) {
	if (key->target == OSK_KEY) {
		shownKeys |= 1u << key->code;
	} else if (key->target == OSK_LETTER) {
		shownLetters |= (uint64_t) 1 << (key - letterKeys);
	}
}

static bool polled(unsigned code) {
	return !(told[code / 32] >> code % 32 & 1) && input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, code);
}

// In netplay the frontend doesn't tell of the keys, as each player's have to reach every device in the same frame. They're
// asked for, and are those of the letters on the screen
static bool shifted;
static void pollKeyboard(void) {
	shifted = false;
	if (!phone->state->typing) {
		return;
	}
	for (unsigned i = 0; i < LETTER_KEYS; i++) {
		uint32_t const c = letterKeys[i].code & 0xFFFF;
		if (letterKeys[i].target == OSK_LETTER && polled(c == '\n' ? RETROK_RETURN : c)) {   // (the others' codes are their characters)
			shownLetters |= (uint64_t) 1 << i;
			shifted |= polled(RETROK_LSHIFT) || polled(RETROK_RSHIFT);
		}
	}
	for (size_t i = 0; i < sizeof(typedOthers) / sizeof(*typedOthers); i++) {
		shownKeys |= polled(typedOthers[i].code) ? 1u << typedOthers[i].key : 0;
	}
}

static void type(uint32_t c) {
	if (typedCount < TYPED) {
		typed[typedCount++] = (uint16_t) c;
	}
}

// The letters pressed since the last frame, as typed
static void typeShown(void) {
	uint64_t const pressed = shownLetters & ~letters.held;
	letters.held = shownLetters;
	for (unsigned i = 0; i < LETTER_KEYS; i++) {
		bool const deletes = (letterKeys[i].code & 0xFFFF) == '\b';
		if (pressed >> i & 1) {
			type(oskHeld(OSK_SHIFT, 0) || shifted ? letterKeys[i].code >> 16 : letterKeys[i].code & 0xFFFF);
			letters.repeat = deletes ? DELETE_DELAY : letters.repeat;
		} else if (deletes && shownLetters >> i & 1 && letters.repeat && !--letters.repeat) {
			type('\b');
			letters.repeat = DELETE_RATE;
		}
	}
}

// The screen with the keyboard on it: a small phone's twice as large, for the letters to be read
static uint32_t shown[TALLEST * WIDEST];

// Its tip is where it touches
static void drawPointer(unsigned w, unsigned h, unsigned scale) {
	static const char* const rows[] = { "#", "##", "#.#", "#..#", "#...#", "#....#", "#.....#", "#......#", "#.......#", "#....####", "#.#..#", "## #..#", "   #..#", "    ##" };
	unsigned const size = scale * (height >= 480 || width >= 480 ? 2 : 1);
	unsigned const left = (unsigned) phone->state->pointerX * scale / 256, top = (unsigned) phone->state->pointerY * scale / 256;
	for (unsigned y = 0; y < sizeof(rows) / sizeof(*rows) * size && top + y < h; y++) {
		const char* const row = rows[y / size];
		for (unsigned x = 0; x < strlen(row) * size && left + x < w; x++) {
			if (row[x / size] != ' ') {
				shown[(top + y) * w + left + x] = row[x / size] == '#' ? 0 : phone->state->touching ? 0xFFC040 : 0xFFFFFF;
			}
		}
	}
}

static void showScreen(void) {
	int const scale = width < 176 && height <= TALLEST / 2 ? 2 : 1;
	unsigned const w = (unsigned) (width * scale), h = (unsigned) (height * scale);
	const uint32_t* picture = phone->state->screen;
	bool const pointer = !oskOpen() && pointerShown();
	if (!oskOpen() && !pointer) {
		video_cb(picture, (unsigned) width, (unsigned) height, (size_t) width * sizeof(*picture));
		return;
	}
	for (unsigned y = 0; y < h; y++) {
		const uint32_t* const from = picture + y / (unsigned) scale * (unsigned) width;
		for (unsigned x = 0; x < w; x++) {
			shown[y * w + x] = from[x / (unsigned) scale];
		}
	}
	if (pointer) {
		drawPointer(w, h, (unsigned) scale);
	} else {
		oskDraw32(shown, w, w, h);
	}
	video_cb(shown, w, h, w * sizeof(*shown));
}

static void updateKeyboard(void) {
	shownKeys = 0;
	shownLetters = 0;
	useKeyboard();
	if (oskHas()) {
		bool const toggle = input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, (unsigned) keyboardButton) ||
			(oskTakesPad() && input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT)) ||
			(told[RETROK_F10 / 32] >> RETROK_F10 % 32 & 1) ||   // (the app's key for R3, which isn't the pad's while it types)
			(phone->state->typing && input_state_cb(0, RETRO_DEVICE_KEYBOARD, 0, RETROK_F10));
		oskUpdate(oskButtons(input_state_cb, 0, toggle));
		oskForEachDown(pressShown);
	}
	pollKeyboard();
	typeShown();
}

// The device's own sensor is only on while a game wants it
static void useSensor(bool on) {
	if (on && !sensors.set_sensor_state && !environ_cb(RETRO_ENVIRONMENT_GET_SENSOR_INTERFACE, &sensors)) {
		memset(&sensors, 0, sizeof(sensors));
	}
	if (on != sensorOn && sensors.set_sensor_state) {
		bool const done = sensors.set_sensor_state(0, on ? RETRO_SENSOR_ACCELEROMETER_ENABLE : RETRO_SENSOR_ACCELEROMETER_DISABLE, 60);
		sensorOn = on && done;
	}
}

// How the phone is tilted. A sensor feels the push that holds it up, so it's away from the side that's down. The stick
// tips the phone from lying flat, half of a right angle at most
static void readTilt(struct PhoneInput* in) {
	int const stickX = stickTilts() ? input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X) : 0;
	int const stickY = stickTilts() ? input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y) : 0;
	enum { DEAD = 0x7FFF / 8 };
	float x = 0, y = 0, z = 0;
	if (stickX * stickX + stickY * stickY > DEAD * DEAD) {
		float const most = 0.70710678f * GRAVITY / 0x7FFF;
		x = (float) -stickX * most;
		y = (float) stickY * most;
		float const left = (float) GRAVITY * GRAVITY - x * x - y * y;
		z = left > 0 ? sqrtf(left) : 0;
	} else if (sensorOn && sensors.get_sensor_input) {
		x = sensors.get_sensor_input(0, RETRO_SENSOR_ACCELEROMETER_X) * 100;
		y = sensors.get_sensor_input(0, RETRO_SENSOR_ACCELEROMETER_Y) * 100;
		z = sensors.get_sensor_input(0, RETRO_SENSOR_ACCELEROMETER_Z) * 100;
	}
	float const all[3] = { x, y, z };
	if (x != 0 || y != 0 || z != 0) {
		for (int i = 0; i < 3; i++) {
			float const most = 2 * GRAVITY;
			in->tilt[i] = (int) (all[i] > most ? most : all[i] > -most ? all[i] : -most) - (i == 2 ? GRAVITY : 0);
		}
	}
}

// Which way a stick moves the pointer: slowly near the middle, to point at small things
static void push(struct PhoneInput* in, unsigned index) {
	enum { DEAD = 0x7FFF / 8 };
	int const x = input_state_cb(0, RETRO_DEVICE_ANALOG, index, RETRO_DEVICE_ID_ANALOG_X), y = input_state_cb(0, RETRO_DEVICE_ANALOG, index, RETRO_DEVICE_ID_ANALOG_Y);
	float const far = sqrtf((float) x * (float) x + (float) y * (float) y) / 0x7FFF;
	if (far * 0x7FFF > DEAD) {
		float const speed = 256 * (far < 1 ? far : 1) / 0x7FFF;
		in->moveX += (int) ((float) x * speed);
		in->moveY += (int) ((float) y * speed);
	}
}

static int within(int move) { return move < -256 ? -256 : move > 256 ? 256 : move; }

static void readPointer(struct PhoneInput* in) {
	push(in, RETRO_DEVICE_INDEX_ANALOG_RIGHT);
	in->tap = touches(RETRO_DEVICE_ID_JOYPAD_R2) && input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_R2);
	if (touch == TOUCH_ONLY) {
		enum { STEP = 128 };
		push(in, RETRO_DEVICE_INDEX_ANALOG_LEFT);
		in->tap |= input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A) != 0;
		in->moveX += STEP * ((input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT) != 0) - (input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT) != 0));
		in->moveY += STEP * ((input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN) != 0) - (input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP) != 0));
	}
	in->moveX = within(in->moveX);
	in->moveY = within(in->moveY);
}

static struct PhoneInput readInput(void) {
	struct PhoneInput in = { 0 };
	updateKeyboard();
	for (int i = 0; i < typedCount; i++) {
		in.typed[i] = typed[i];
	}
	typedCount = 0;
	in.keys = typedKeys | shownKeys;
	if (oskTakesPad()) {
		return in;
	}
	for (size_t i = 0; i < BUTTONS; i++) {
		if ((int) buttons[i].button != keyboardButton && !touches(buttons[i].button) && !points(buttons[i].button) && input_state_cb(0, RETRO_DEVICE_JOYPAD, 0, buttons[i].button)) {
			enum PhoneKey const key = buttons[i].key;
			in.keys |= key >= KEY_UP && key <= KEY_RIGHT ? direction(key, arrowsAreNumbers) : 1u << key;
		}
	}
	in.keys |= leftStick && !(pointing() && touch == TOUCH_ONLY) ? stick(stickDpadHeld(input_state_cb, 0), arrowsAreNumbers) : 0;
	in.keys |= stickTilts() || pointing() ? 0 : stick(stickToDpad(input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X),
		input_state_cb(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y)), !arrowsAreNumbers);
	if (input_state_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED)) {
		int const x = input_state_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X) + 0x7FFF;
		int const y = input_state_cb(0, RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y) + 0x7FFF;
		in.touching = true;
		in.touchX = x < 0 ? 0 : x * width / 0xFFFF < width ? x * width / 0xFFFF : width - 1;
		in.touchY = y < 0 ? 0 : y * height / 0xFFFF < height ? y * height / 0xFFFF : height - 1;
	}
	if (pointing()) {
		readPointer(&in);
	}
	readTilt(&in);
	return in;
}

// --- The frontend

void retro_set_environment(retro_environment_t cb) {
	environ_cb = cb;
	bool noGame = false;
	cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &noGame);
	arqVfsSetup(cb);
	optionsGive(cb, &options);
	struct retro_log_callback log;
	logger = cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log) ? log.log : NULL;
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void) cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }
void retro_init(void) { oskSquarePixels(true); }
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void) port, (void) device; }

void retro_get_system_info(struct retro_system_info* info) {
	memset(info, 0, sizeof(*info));
	info->library_name = "arqJ2ME";
	info->library_version = "1.0.1";
	info->valid_extensions = "jar|jad|zip";
	// (A .zip as it is: its .jad would be lost if the frontend took the .jar out. And by its path, since RetroArch
	// can't read a .zip that it may not look into)
	info->need_fullpath = true;
	info->block_extract = true;
}

void retro_get_system_av_info(struct retro_system_av_info* info) {
	memset(info, 0, sizeof(*info));
	info->geometry.base_width = (unsigned) width;
	info->geometry.base_height = (unsigned) height;
	info->geometry.max_width = WIDEST;
	info->geometry.max_height = TALLEST;
	info->geometry.aspect_ratio = (float) width / (float) height;
	info->timing.fps = 60;
	info->timing.sample_rate = SOUND_HZ;
}

unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

static void rumble(bool on) {
	if (on != rumbling && rumbler) {
		rumbler(0, RETRO_RUMBLE_STRONG, on ? 0xC000 : 0);
		rumbler(0, RETRO_RUMBLE_WEAK, on ? 0xC000 : 0);
	}
	rumbling = on;
}

static void logLine(void* user, const char* text);

// --- The phone's files, for a game that has any: a file of the core's own beside the save file, as it can be big and
// RetroArch only keeps one. It's written when they've been left alone for a second, and at the end

enum { FILES_WAIT = 60 };

static char filesPath[4096];
static uint32_t filesKept, filesSeen;
static int filesWait;

static void loadFiles(const char* game) {
	const char* folder = NULL;
	filesPath[0] = 0;
	if (!phone->files || !game || !environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &folder) || !folder || !*folder) {
		return;
	}
	const char* const slash = strrchr(game, '/');
	const char* const name = slash ? slash + 1 : game;
	const char* const dot = strrchr(name, '.');
	int const length = snprintf(filesPath, sizeof(filesPath), "%s/%.*s.files", folder, (int) (dot && dot > name ? (size_t) (dot - name) : strlen(name)), name);
	if (length < 0 || (size_t) length + 4 >= sizeof(filesPath)) {
		filesPath[0] = 0;
		return;
	}
	size_t size = 0;
	uint8_t* const saved = arqReadFile(filesPath, &size);
	if (saved && size <= FILES_SIZE) {
		memcpy(phone->files, saved, size);
	}
	free(saved);
	filesCheck(phone->files);
	filesKept = filesSeen = filesChanges(phone->files);
	filesWait = 0;
}

static void keepFiles(void) {
	char path[sizeof(filesPath) + 4];
	size_t const size = filesLength(phone->files);
	snprintf(path, sizeof(path), "%s.new", filesPath);
	FILE* const f = fopen(path, "wb");
	bool good = f && fwrite(phone->files, 1, size, f) == size;
	good = f && !fclose(f) && good;
	filesKept = filesChanges(phone->files);
	if (!good || rename(path, filesPath)) {
		logLine(NULL, "the game's files couldn't be saved");
		remove(path);
	}
}

static void watchFiles(void) {
	uint32_t const now = filesPath[0] ? filesChanges(phone->files) : 0;
	if (!filesPath[0] || now == filesKept) {
		return;
	}
	if (now != filesSeen) {
		filesSeen = now;
		filesWait = FILES_WAIT;
	} else if (--filesWait <= 0) {
		keepFiles();
	}
}

// --- A game's first start. What it was made for takes seconds to find on a slow handheld, so it's done by another thread,
// with a picture meanwhile that says so. Whoever asks for a state then waits for the end of it: runs are the same as ever

static struct {
	bool going, ready;          // ready: the thread is done, under the lock
	bool saves;                 // this session began so: saves are in kept below, where the frontend was told they are
	bool asked;
	pthread_t thread;
	pthread_mutex_t lock;
	pthread_cond_t change;
	struct PhoneConfig config;
	char name[96], game[4096];
	int w, h, keys;
	enum KeyLayout maker;
	bool chosen, known, ask;
	struct Fonts* fonts;
	uint32_t* picture;
	int frames;
} first = { .lock = PTHREAD_MUTEX_INITIALIZER, .change = PTHREAD_COND_INITIALIZER };
static uint8_t kept[STORE_SIZE];
static uint32_t keptChanges;
static bool keepNow;
__attribute__((weak)) bool inApp;   // (app/hooks.c has it on)

static void endFirst(void);

static void endFirst(void);
static bool foundWithin(int ms);
static bool finishFirst(void);
static void showWait(void);
static void keepSaves(void);

void retro_run(void) {
	input_poll_cb();
	bool updated = false;
	if (environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &updated) && updated) {
		readOptions();
		describeInput();
	}
	if (!phone && !(first.going && foundWithin(12) && finishFirst())) {
		showWait();
		return;
	}
	static bool offered;
	if (sensing != (phone->state->sensing != 0) || offered != unheeded()) {
		sensing = phone->state->sensing != 0;
		offered = unheeded();
		describeInput();
	}
	useSensor(sensing && tiltWith & TILT_SENSOR);
	struct PhoneInput const in = readInput();
	phone->speaker = speaker;
	phoneFrame(phone, &in, budget);
	watchFiles();
	keepSaves();
	askForKeyboard(phone->state->typing != 0);
	rumble(rumbles && phone->state->vibrate > 0);
	if (phone->vm->s->exited) {
		environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
	}
	audio_batch_cb(phone->audio[0], FRAME_SAMPLES);
	showScreen();
}

// --- Loading

// What a program prints, a line at a time
static void print(void* user, const char* text, size_t length) {
	(void) user;
	static char line[512];
	static size_t at;
	for (size_t i = 0; i < length; i++) {
		if (text[i] != '\n' && at < sizeof(line) - 1) {
			line[at++] = text[i];
			continue;
		}
		line[at] = 0;
		at = 0;
		if (logger) {
			logger(RETRO_LOG_INFO, "%s\n", line);
		}
	}
}

static void logLine(void* user, const char* text) {
	(void) user;
	if (logger) {
		logger(RETRO_LOG_WARN, "arqJ2ME: %s\n", text);
	}
}

// The player's date and time, as the phone's clock has it (its time zone is GMT)
static int64_t playersTime(void) {
	time_t const now = time(NULL);
	const struct tm* const t = localtime(&now);
	if (!t || t->tm_year < 100) {
		return 946684800000;
	}
	int64_t const years = t->tm_year - 100;
	int64_t const days = 10957 + 365 * years + (years + 3) / 4 + t->tm_yday;
	return (((days * 24 + t->tm_hour) * 60 + t->tm_min) * 60 + (t->tm_sec < 60 ? t->tm_sec : 59)) * 1000;
}

// The file of the same name with another extension, or name in the same folder
static uint8_t* readBeside(const char* path, const char* extension, const char* name, size_t* size) {
	char beside[4096];
	const char* const slash = strrchr(path, '/');
	const char* const dot = strrchr(path, '.');
	size_t const keep = name ? (slash ? (size_t) (slash + 1 - path) : 0) : dot && dot > slash ? (size_t) (dot - path) : strlen(path);
	if (keep + strlen(name ? name : extension) >= sizeof(beside)) {
		return NULL;
	}
	memcpy(beside, path, keep);
	strcpy(beside + keep, name ? name : extension);
	return arqReadFile(beside, size);
}

static bool openPackage(const struct retro_game_info* game) {
	const char* error = "the file can't be read";
	bool opened = false;
	size_t size = game->size;
	uint8_t* const read = game->data ? NULL : arqReadFile(game->path, &size);
	const uint8_t* const data = game->data ? game->data : read;
	if (data && game->path && arqHasExtension(game->path, "jad")) {
		// Its .jar is the file of the same name, or the one it names
		size_t jarSize = 0;
		uint8_t* jar = readBeside(game->path, ".jar", NULL, &jarSize);
		if (!jar) {
			char* const jad = calloc(1, size + 1);
			struct Package named = { .descriptor = jad ? memcpy(jad, data, size) : NULL };
			char url[1024];
			if (packageAttribute(&named, "MIDlet-Jar-URL", url, sizeof(url))) {
				const char* const slash = strrchr(url, '/');
				jar = readBeside(game->path, NULL, slash ? slash + 1 : url, &jarSize);
			}
			free(jad);
		}
		error = "the .jad's .jar isn't beside it";
		opened = jar && packageOpen(&package, jar, jarSize, &error);
		free(jar);
		if (opened) {
			packageDescribe(&package, data, size);
		}
	} else if (data) {
		opened = packageOpen(&package, data, size, &error);
		if (opened && !package.descriptor && game->path) {
			size_t jadSize = 0;
			uint8_t* const jad = readBeside(game->path, ".jad", NULL, &jadSize);
			if (jad) {
				packageDescribe(&package, jad, jadSize);
			}
			free(jad);
		}
	}
	free(read);
	if (!opened) {
		arqLoadError(environ_cb, logger, "arqJ2ME", "%s", error);
	}
	return opened;
}

static struct PhoneConfig phoneConfig(void) {
	return (struct PhoneConfig) { .package = &package, .width = width, .height = height, .layout = layout, .noSensor = tiltWith == TILT_NONE, .heapSize = HEAP_SIZE,
		.startMs = playersTime(), .print = print, .log = logLine };
}

static bool start(void) {
	struct PhoneConfig const config = phoneConfig();
	char error[256];
	phone = phoneOpen(&config, error, sizeof(error));
	if (!phone) {
		arqLoadError(environ_cb, logger, "arqJ2ME", "%s", error);
	}
	return phone;
}

void retro_unload_game(void) {
	rumble(false);
	useSensor(false);
	sensing = false;
	askForKeyboard(false);
	oskUse(NULL, 0);
	memset(&letters, 0, sizeof(letters));
	if (phone && filesPath[0] && filesChanges(phone->files) != filesKept) {
		keepFiles();
	}
	filesPath[0] = 0;
	if (first.going) {
		phoneTrialsStop(true);
		endFirst();
		phoneTrialsStop(false);
	}
	first.saves = false;
	phoneClose(phone);
	phone = NULL;
	packageClose(&package);
}

// What a game was found to be made for is kept in the save folder, as finding it takes seconds on a slow handheld: a
// line for each game, by what's in its files. A file that's from other rules, or too long, is started again.
static const char* foundFile(char* path, size_t size) {
	const char* folder = NULL;
	if (!environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &folder) || !folder || !*folder) {
		return NULL;
	}
	int const length = snprintf(path, size, "%s/arqJ2ME screens.txt", folder);
	return length > 0 && (size_t) length < size ? path : NULL;
}

static void foundName(char* name, size_t size, const char* screen) {
	uint32_t jar, jad;
	packageSums(&package, &jar, &jad);
	snprintf(name, size, "%08x-%u-%08x-%s", jar, (unsigned) package.jarSize, jad, screen);
}

static FILE* openFound(const char* path, const char* mode) {
	int rules = 0;
	FILE* const f = fopen(path, mode);
	if (f && *mode == 'r' && (fscanf(f, "arqJ2ME screens %d\n", &rules) != 1 || rules != FOUND_BY)) {
		fclose(f);
		return NULL;
	}
	return f;
}

static bool recall(const char* name, int* w, int* h, int* keys) {
	char path[4096], line[160], other[96];
	const char* const at = foundFile(path, sizeof(path));
	FILE* const f = at ? openFound(at, "r") : NULL;
	bool found = false;
	while (f && fgets(line, sizeof(line), f)) {
		int a, b, c;
		if (sscanf(line, "%95s %dx%d %d", other, &a, &b, &c) == 4 && !strcmp(name, other) && a > 0 && a <= WIDEST && b > 0 && b <= TALLEST &&
			c >= -1 && c < KEY_LAYOUTS) {
			*w = a, *h = b, *keys = c;
			found = true;
		}
	}
	if (f) {
		fclose(f);
	}
	return found;
}

static void remember(const char* name, int w, int h, int keys) {
	char path[4096];
	const char* const at = foundFile(path, sizeof(path));
	if (!at) {
		return;
	}
	FILE* f = openFound(at, "r");
	bool const more = f && !fseek(f, 0, SEEK_END) && ftell(f) < 1 << 18;
	// (The last line can have been cut off, when the power went: the next one doesn't go on from there)
	bool const whole = more && !fseek(f, -1, SEEK_END) && fgetc(f) == '\n';
	if (f) {
		fclose(f);
	}
	f = fopen(at, more ? "a" : "w");
	if (f) {
		if (!more) {
			fprintf(f, "arqJ2ME screens %d\n", FOUND_BY);
		}
		fprintf(f, "%s%s %dx%d %d\n", !more || whole ? "" : "\n", name, w, h, keys);
		fclose(f);
	}
}

static void find(void) {
	if (!first.chosen && !first.known) {
		phoneSize(&first.config, &first.w, &first.h);
	}
	first.config.width = first.w;
	first.config.height = first.h;
	first.keys = first.ask ? (int) phoneMaker(&first.config) : first.keys;
}

static void* finder(void* unused) {
	(void) unused;
	find();
	pthread_mutex_lock(&first.lock);
	first.ready = true;
	pthread_cond_signal(&first.change);
	pthread_mutex_unlock(&first.lock);
	return NULL;
}

// Whether it's done, after no longer than this
static bool foundWithin(int ms) {
	struct timespec until;
	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_nsec += ms * 1000000L;
	until.tv_sec += until.tv_nsec / 1000000000;
	until.tv_nsec %= 1000000000;
	pthread_mutex_lock(&first.lock);
	while (!first.ready && !pthread_cond_timedwait(&first.change, &first.lock, &until)) {}
	bool const ready = first.ready;
	pthread_mutex_unlock(&first.lock);
	return ready;
}

static void endFirst(void) {
	pthread_join(first.thread, NULL);
	first.going = false;
	fontsClose(first.fonts);
	free(first.picture);
	first.fonts = NULL;
	first.picture = NULL;
}

// The screen and the keys are known: the game can start
static bool begin(void) {
	width = first.w;
	height = first.h;
	layout = first.maker == (enum KeyLayout) -1 ? (enum KeyLayout) first.keys : first.maker;
	if (!first.known || first.ask) {
		remember(first.name, first.w, first.h, first.keys);
	}
	if (!start()) {
		return false;
	}
	touch = packageTouch(&package);
	describeInput();
	loadFiles(first.game[0] ? first.game : NULL);
	return true;
}

static bool finishFirst(void) {
	endFirst();
	if (!begin()) {
		environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
		return false;
	}
	memcpy(phone->state->store, kept, STORE_SIZE);
	keepNow = true;
	struct retro_system_av_info info;
	retro_get_system_av_info(&info);
	environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &info.geometry);
	return true;
}

// For what can't be answered before the game runs
static bool started(void) { return phone || (first.going && finishFirst()); }

static void keepSaves(void) {
	if (first.saves && phone && (keepNow || keptChanges != phone->state->storeChanges)) {
		memcpy(kept, phone->state->store, STORE_SIZE);
		keptChanges = phone->state->storeChanges;
		keepNow = false;
	}
}

static void writeLine(const char* text, int y) {
	int wide = 0;
	for (const char* c = text; *c; c++) {
		wide += fontGlyph(first.fonts, 0, (unsigned char) *c)->advance;
	}
	int x = (width - wide) / 2;
	for (const char* c = text; *c; c++) {
		const struct Glyph* const g = fontGlyph(first.fonts, 0, (unsigned char) *c);
		for (int j = 0; j < g->h; j++) {
			for (int i = 0; i < g->w; i++) {
				int const at = x + g->x + i, down = y + fontBaseline(first.fonts, 0) + g->y + j;
				if (at >= 0 && at < width && down >= 0 && down < height) {
					first.picture[down * width + at] |= g->alpha[j * g->w + i] * 0x010101u;
				}
			}
		}
		x += g->advance;
	}
}

static void showWait(void) {
	static const int16_t quiet[2 * FRAME_SAMPLES];
	size_t const dots = (size_t) width * (size_t) height;
	if (first.fonts && first.picture) {
		memset(first.picture, 0, dots * sizeof(*first.picture));
		int const line = fontHeight(first.fonts, 0) * 5 / 4;
		writeLine("Preparing this game", height / 2 - 2 * line);
		writeLine("for its first start", height / 2 - line);
		// (Three squares that light up in turn: it hasn't stopped)
		for (int i = 0; i < 3; i++) {
			uint32_t const color = first.frames / 20 % 3 == i ? 0xFFFFFF : 0x505050;
			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++) {
					first.picture[(height / 2 + line + y) * width + width / 2 - 24 + 20 * i + x] = color;
				}
			}
		}
	}
	first.frames++;
	audio_batch_cb(quiet, FRAME_SAMPLES);
	video_cb(first.picture, (unsigned) width, (unsigned) height, (size_t) width * sizeof(*first.picture));
}

// The screen and the keys, for the game in config. False when the game can't start; it may only be about to
static bool readPhone(const struct PhoneConfig* config, const char* game) {
	static const struct OptionChoice makers[] = { { "nokia", LAYOUT_COMMON }, { "siemens", LAYOUT_SIEMENS }, { "motorola", LAYOUT_MOTOROLA },
		{ "lg", LAYOUT_LG } };
	int const maker = optionChoice(environ_cb, "arq_j2me_keys", makers, sizeof(makers) / sizeof(*makers), -1);
	const char* const size = optionValue(environ_cb, "arq_j2me_screen");
	int w = 240, h = 320, keys = -1;
	first.chosen = size && sscanf(size, "%dx%d", &w, &h) == 2 && w > 0 && w <= WIDEST && h > 0 && h <= TALLEST;
	foundName(first.name, sizeof(first.name), first.chosen ? size : "auto");
	first.known = recall(first.name, &w, &h, &keys);
	if (!first.chosen && !first.known) {
		w = 240, h = 320;
	}
	first.config = *config;
	first.w = w, first.h = h, first.keys = keys;
	first.maker = (enum KeyLayout) maker;
	first.ask = maker < 0 && keys < 0;
	first.ready = first.saves = first.asked = false;
	first.frames = 0;
	snprintf(first.game, sizeof(first.game), "%s", game ? game : "");
	if ((first.chosen || first.known) && !first.ask) {
		return begin();
	}
	if (pthread_create(&first.thread, NULL, finder, NULL)) {
		find();
		return begin();
	}
	first.going = true;
	if (foundWithin(300)) {
		endFirst();
		return begin();
	}
	width = 240, height = 320;
	first.fonts = fontsOpen(width, height);
	first.picture = calloc((size_t) width * (size_t) height, sizeof(*first.picture));
	first.saves = true;
	memset(kept, 0, sizeof(kept));
	return true;
}

bool retro_load_game(const struct retro_game_info* game) {
	enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
	if (!game || !environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
		return false;
	}
	readOptions();
	struct retro_rumble_interface pad = { 0 };
	rumbler = environ_cb(RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE, &pad) ? pad.set_rumble_state : NULL;
	rumbling = false;
	if (!openPackage(game)) {
		retro_unload_game();
		return false;
	}
	struct PhoneConfig config = phoneConfig();
	if (!readPhone(&config, game->path)) {
		retro_unload_game();
		return false;
	}
	return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info* info, size_t num) {
	(void) type, (void) info, (void) num;
	return false;
}

void retro_reset(void) {
	if (!started()) {
		return;
	}
	struct PhoneConfig const config = phoneConfig();
	phoneReset(phone, &config);
	keepNow = true;
}

// (The keyboard's follows the phone's. A state from before there was one is without, and closes it)
size_t retro_serialize_size(void) {
	if (first.going && inApp && !first.asked) {
		first.asked = true;
		return 1;   // (the app only asks whether there are states at first)
	}
	return started() ? vmStateSize(phone->vm) + OSK_STATE_SIZE + LETTERS_SIZE : 0;
}

bool retro_serialize(void* data, size_t size) {
	if (!started() || size < retro_serialize_size()) {
		return false;
	}
	vmSave(phone->vm, data);
	uint8_t* const after = (uint8_t*) data + vmStateSize(phone->vm);
	oskSave(after);
	for (int i = 0; i < 8; i++) {
		after[OSK_STATE_SIZE + i] = (uint8_t) (letters.held >> 8 * i);
	}
	after[OSK_STATE_SIZE + 8] = letters.repeat;
	return true;
}

bool retro_unserialize(const void* data, size_t size) {
	if (!started() || !phoneLoad(phone, data, size)) {
		return false;
	}
	keepNow = true;
	bool const has = size >= retro_serialize_size();
	const uint8_t* const after = (const uint8_t*) data + vmStateSize(phone->vm);
	useKeyboard();
	oskLoad(after, has ? OSK_STATE_SIZE : 0);
	memset(&letters, 0, sizeof(letters));
	for (int i = 0; has && i < 8; i++) {
		letters.held |= (uint64_t) after[OSK_STATE_SIZE + i] << 8 * i;
	}
	letters.repeat = has ? after[OSK_STATE_SIZE + 8] : 0;
	return true;
}

void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned index, bool enabled, const char* code) {
	(void) index, (void) enabled, (void) code;
}

void* retro_get_memory_data(unsigned id) {
	if (first.saves && id == RETRO_MEMORY_SAVE_RAM) {
		return kept;
	}
	return !phone ? NULL : id == RETRO_MEMORY_SAVE_RAM ? phone->state->store : id == RETRO_MEMORY_SYSTEM_RAM ? phone->vm->heap : NULL;
}

size_t retro_get_memory_size(unsigned id) {
	if (first.saves && id == RETRO_MEMORY_SAVE_RAM) {
		return STORE_SIZE;
	}
	return !phone ? 0 : id == RETRO_MEMORY_SAVE_RAM ? STORE_SIZE : id == RETRO_MEMORY_SYSTEM_RAM ? phone->vm->s->heapSize : 0;
}
