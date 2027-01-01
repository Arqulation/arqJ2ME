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
enum KeyLayout { LAYOUT_COMMON, LAYOUT_SIEMENS, LAYOUT_MOTOROLA, LAYOUT_LG, KEY_LAYOUTS };

enum { GRAVITY = 981 };   // cm/s^2
enum { STORE_SIZE = 256 << 10, FILES_SIZE = 2 << 20, EVENTS = 64, TYPED = 8, SOUNDS = 16, VOICES = 32 };
// (Sound's time goes in blocks of 49 samples, 900 a second)
enum { SOUND_HZ = 44100, SOUND_CLOCK = 900, FRAME_SAMPLES = SOUND_HZ / 60 };

// What happens to the phone, as src/lib's arq/Phone has it
enum PhoneEventType { EVENT_NONE, EVENT_PRESS, EVENT_RELEASE, EVENT_REPEAT, EVENT_TOUCH, EVENT_DRAG, EVENT_LIFT, EVENT_TYPED, EVENT_SOUND };

struct PhoneInput {
	uint32_t keys;              // held, a bit for each PhoneKey
	bool touching;
	int touchX, touchY;         // on the screen, in its dots
	int moveX, moveY;           // the pointer, for those without a touch screen: -256 to 256, at most
	bool tap;                   // it touches the screen where it is
	uint16_t typed[TYPED];      // characters from a keyboard, 0 after the last
	int tilt[3];                // from lying flat on its back: more push along x, y and z, in cm/s^2
};

struct PhoneEvent { int32_t type, a, b; };

struct Channel { uint8_t program, volume, expression, pan, range, pedal; uint16_t bend, parameter; };
struct Playing {
	int32_t id;                 // 0 for none
	uint32_t data;              // a byte[]
	int32_t recorded, rate, loops, volume, ending;
	uint32_t clock, at, fraction;
	struct Channel channels[16];
};
struct Voice {
	int32_t sound, channel, note, velocity, hz, patch, stage, rising, held, age, beats;   // sound from 1, 0 for a free one
	int32_t level[2], last[2];
	uint32_t phase[2], noise;
	int32_t own;                // from 1, one of the voices the tune brought: then these are its four waves'
	int32_t quiet[4], before[4][2];   // how far below full (dB * 2^20), and the last two samples
	uint32_t turn[4];
	uint8_t falling[4];
};

enum { UNHEEDED_MANY = 4 };   // a game that takes touches as well may be waiting for one by then
enum { POINTER_NEW, POINTER_USED, POINTER_AWAY };   // not used so far; used last; the screen itself was touched since

struct PhoneState {
	int32_t width, height, layout;
	int32_t permit, parked;     // for the thread that waits for events: one is there; its number from 1, 0 for none
	uint32_t eventAt, eventCount;
	struct PhoneEvent events[EVENTS];
	uint32_t keys;
	int32_t repeatKey, repeatIn;
	int32_t touching, touchX, touchY;
	int32_t pointer, pointerX, pointerY;   // which of the POINTER_; where it is, in 256ths of a dot
	int32_t unheeded, answerIn;            // how often in a row a key did nothing to the screen; frames left to see if one does
	uint32_t before;                       // the screen's sum when it was pressed
	int32_t vibrate;            // frames left
	int32_t light;
	int32_t typing;             // there's something to type into on the screen
	int32_t sensor, sensing;    // it has one for how it's tilted; the game uses it
	int32_t tilt[3];
	uint32_t soundCount;
	int32_t voiceAge;
	struct Playing sounds[SOUNDS];
	struct Voice voices[VOICES];
	int32_t speaker[3][4];      // what the speaker's filters remember
	uint32_t storeChanges;
	int32_t started;            // the first frame has begun, and the save file been looked at
	uint8_t store[STORE_SIZE];
	uint32_t screen[];          // width * height, 0x00RRGGBB
};

struct PhoneConfig {
	const struct Package* package;
	int width, height;
	enum KeyLayout layout;
	bool noSensor;              // for how it's tilted
	uint32_t heapSize;          // twice as much with a big screen: the phones with one had more, and their games' pictures need it
	int64_t startMs;
	void* user;
	void (*print)(void* user, const char* text, size_t length);
	void (*log)(void* user, const char* text);
};

struct Fonts;

// Where a game draws: for finding out the size of the screen it was made for
enum { DRAWN_BOXES = 64, DRAWN_PICTURES = 32 };
struct Drawn {
	bool watched;                       // the picture is wanted as well
	bool turn;                          // it wrote something about turning the phone
	int onSide, upright;                // pictures drawn turned by a quarter, and the others and texts
	int x0, y0, x1, y1;                 // since the last time it was shown
	struct { int x0, y0, x1, y1, count; } boxes[DRAWN_BOXES];
	struct Placed { int x, y, width, height, count; } pictures[DRAWN_PICTURES], fills[DRAWN_PICTURES];   // the big ones, whole, even where they're cut off
};

struct Phone {
	struct Vm* vm;
	struct PhoneState* state;
	uint8_t* files;                     // FILES_SIZE bytes of the state (files.c), NULL for a game that doesn't use them
	const struct Package* package;
	struct Fonts* fonts;
	int width, height, layout;
	int missed;                        // attributes the game asked for and hasn't got
	bool mute;                          // nobody hears it: its sound only goes on, and is silent
	bool speaker;                       // the sound is as from a phone's own speaker
	int16_t audio[FRAME_SAMPLES][2];   // the last frame's
	struct Drawn* drawn;               // NULL when nobody wants to know
	// Where the fields of the library's classes that C reads are
	struct { uint32_t pixels, width, height, x0, y0, x1, y1, tx, ty, color, dotted; } graphics;
};

// NULL, with why in error, when the game can't start. The package is the caller's, kept until phoneClose.
struct Phone* phoneOpen(const struct PhoneConfig* config, char* error, size_t errorSize);
void phoneClose(struct Phone* phone);
// The screen the game was made for (size.c), by trying it for some seconds of its time; false when it doesn't show
bool phoneSize(const struct PhoneConfig* config, int* width, int* height);
// Whose phones it was made for. FOUND_BY goes up when either would find something else for some game.
enum { FOUND_BY = 33 };
enum KeyLayout phoneMaker(const struct PhoneConfig* config);
// From another thread: whatever's being tried ends soon, and what it answers means nothing
void phoneTrialsStop(bool stop);
void phoneFrame(struct Phone* phone, const struct PhoneInput* input, int32_t budget);
// A state (vmSave's) into it, false when it isn't this game's on this phone
bool phoneLoad(struct Phone* phone, const void* data, size_t size);
// Turned off and on. What's in the record stores stays, and everything where it is. False when there's no memory for it.
bool phoneReset(struct Phone* phone, const struct PhoneConfig* config);

// --- Between the phone's own files

static inline struct Phone* phoneOf(const struct Vm* vm) { return vm->user; }

extern const struct NativeName phoneNatives[], graphicsNatives[], storeNatives[], filesNatives[], soundNatives[], nokiaNatives[], renderNatives[];

void phonePost(struct Vm* vm, enum PhoneEventType type, int a, int b);

// Drawing (graphics.c): where a Graphics draws, false when nothing would show
struct Surface {
	uint32_t* pixels;
	int64_t width, height;
	int64_t x0, y0, x1, y1;     // the clip, inside the picture
	int64_t tx, ty;
	uint32_t color;
	bool dotted;
	struct Drawn* drawn;        // it's as big as the screen, and somebody wants to know
	bool unseen;                // but only where things are drawn: the dots themselves can be left out
};
bool surfaceOf(const struct Vm* vm, uint32_t g, struct Surface* s);
// w by h dots from sx, sy in a picture stride wide, turned as Sprite's TRANS_ has it, to x, y
void blit(const struct Surface* s, const uint32_t* from, int64_t stride, int64_t sx, int64_t sy, int64_t w, int64_t h, int turn, int64_t x, int64_t y,
	bool opaque);
void drawSpan(const struct Surface* s, int64_t from, int64_t to, int64_t y, uint32_t color);
void payDrawing(struct Vm* vm, int64_t pixels);
void noteView(struct Phone* phone, int64_t x0, int64_t y0, int64_t x1, int64_t y1);   // a part of the screen that's all drawn in 3D

// Sound (sound.c)
void soundTables(void);     // before anything that plays, and before any other thread does
void amrTables(void);       // (one of them)
void soundFrame(struct Phone* phone);
// Sound files (tunes.c): a tune's events, by time, or a recording's 16-bit samples, malloc'ed
enum { TONE_ON = 0xF1, TONE_OFF = 0xF2, TUNE_END = 0xFF };   // besides MIDI's own; TONE_ON has its Hz in a and b
struct SoundEvent { uint32_t time; uint8_t status, a, b, voice; };   // voice: a note's, from 1, of those after the tune
// Voices a tune brings along are after its end, FM_BYTES each, as Yamaha's sound chips had them: two bytes for all of it and seven
// for each of four waves. One last event says how many, in its time.
enum { FM_BYTES = 32, MOST_FM = 128, TUNE_VOICES = 0xF3, FM_DRUM = 0x80 };   // (FM_DRUM: a recording of the chip's, and its number)
enum TuneKind { TUNE_ANY, TUNE_TONES };
struct Tune { uint8_t* data; size_t size; bool recorded; int32_t rate, ms; };
bool phoneTune(const uint8_t* data, size_t size, enum TuneKind kind, struct Tune* tune);
bool phoneMp3(const uint8_t* data, size_t size, struct Tune* tune);   // (mp3.c)
bool phoneAac(const uint8_t* data, size_t size, struct Tune* tune);   // (aac.c) one that has its own frame headers
bool phoneAacFrames(const uint8_t* config, size_t configSize, const uint8_t* frames, size_t size, struct Tune* tune);   // each after its length, 4 bytes
// A recording on its way in (recording.c), all in one channel. each: how many samples go into one that's kept. False once it's full
struct Recording { int16_t* out; size_t count; int rate, each, sum, summed; };
size_t pastTags(const uint8_t* data, size_t size);   // where a recording starts, after its name and so on
bool keepSound(struct Recording* r, const int16_t* pcm, int count, int channels, int rate);
bool keptSound(struct Recording* r, struct Tune* tune);
// GSM speech in blocks of 65 bytes, each 320 samples to out (gsm.c); how many in all
enum { GSM_BYTES = 65, GSM_SAMPLES = 320 };
size_t phoneGsm(const uint8_t* data, size_t size, int16_t* out);

// The record stores' memory (store.c): made good when it isn't what the phone wrote
void storeCheck(uint8_t* store);
// The files' memory: the same, how often it's changed, and how much of it there's to keep
void filesCheck(uint8_t* files);
uint32_t filesChanges(const uint8_t* files);
size_t filesLength(const uint8_t* files);

// Text (fonts.c). A font is its number: Font's style | size | face.
struct Glyph { int16_t x, y, w, h, advance; bool over; const uint8_t* alpha; };   // x and y from the pen, on the baseline; over: in the middle of the letter before it
struct Fonts* fontsOpen(int width, int height);
void fontsClose(struct Fonts* fonts);
const struct Glyph* fontGlyph(struct Fonts* fonts, int font, unsigned code);
int fontHeight(struct Fonts* fonts, int font);
int fontBaseline(struct Fonts* fonts, int font);
// Text in the order and the shapes it's drawn in (scripts.c), malloc'ed, and how much that is. NULL when it's as stored.
uint16_t* scriptText(const uint16_t* text, uint32_t* count);
bool scriptMark(unsigned code);   // a sign above or under a Hebrew or Arabic letter

// Pictures (png.c, jpeg.c, bitmaps.c): malloc'ed pixels as 0xAARRGGBB, NULL when it can't be read
uint32_t* phoneJpeg(const uint8_t* data, size_t size, int* width, int* height);
uint32_t* phoneBmp(const uint8_t* data, size_t size, int* width, int* height);
uint32_t* phoneGif(const uint8_t* data, size_t size, int* width, int* height, bool* alpha);
uint32_t* phonePng(const uint8_t* data, size_t size, int* width, int* height, bool* alpha);
// A picture file of any of these kinds, kept for when it's asked for again (seen.c); NULL when it isn't one. pictureDone
// lets go of it. They're kept as long as somebody holds: every phone that's open does.
struct Seen { uint32_t* pixels; int width, height; bool alpha, alone; uint8_t* data; size_t size; uint32_t sum, turn; int users; };
const struct Seen* pictureSeen(const uint8_t* data, size_t size);
void pictureDone(const struct Seen* picture);
void picturesHold(bool more);

#endif
