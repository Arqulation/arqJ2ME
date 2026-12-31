/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ARQ_J2ME_VM_H
#define ARQ_J2ME_VM_H

// The Java virtual machine: CLDC 1.1's bytecodes, objects, threads and class loading.
//
// What it holds is in two parts. The program (struct Class and what hangs from it) is read from the class
// library and the game's .jar when the game loads. It is the same for every load of the same files, so it
// isn't in a save state. Everything that changes as the game runs is in struct VmState and the arrays behind
// it, one block of memory with no pointers in it: objects, threads and methods are numbers. A save state is
// that block.
//
// Time is the machine's own. A thread's code uses up time by its length in bytes, a native method by what
// it does, and the clock, the sleeping threads and the turns the threads take all follow from that. Nothing
// reads the host's clock, so the same input gives the same run on any device.
//
// A game's code isn't trusted to use its values as the types they are. Every address it makes is wrapped to
// the heap, so code that lies can only spoil its own objects.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint32_t Ref;   // an object: where it is in the heap, 0 for null

// An object's type: a class's number, and how many dimensions of array of it
#define TYPE(id, dims) ((uint32_t) (id) | (uint32_t) (dims) << 16)
#define TYPE_ID(type) ((type) & 0xFFFF)
#define TYPE_DIMS(type) ((type) >> 16 & 0xFF)
#define TYPE_FREE 0xFFFFFFFFu   // a hole in the heap: its size and the next hole follow
#define TYPE_NONE 0xFFFFFFFFu   // a class that isn't there

// The primitive types have numbers as classes do, newarray's less 3
enum { T_BOOLEAN = 1, T_CHAR, T_FLOAT, T_DOUBLE, T_BYTE, T_SHORT, T_INT, T_LONG, T_VOID, FIRST_CLASS = 16 };

enum {
	ACC_PUBLIC = 1, ACC_PRIVATE = 2, ACC_PROTECTED = 4, ACC_STATIC = 8, ACC_FINAL = 0x10, ACC_SYNCHRONIZED = 0x20, ACC_NATIVE = 0x100,
	ACC_INTERFACE = 0x200, ACC_ABSTRACT = 0x400,
};

enum {
	VM_THREADS = 64,
	STACK_SLOTS = 16384,        // a thread's stack, in 32-bit slots
	RECENT = 16,                // the last objects an instruction or native method made, kept from the collector
	VM_ROOTS = 32,              // objects the class library's C code holds on to
	OBJECT_HEADER = 8, ARRAY_HEADER = 12,
	HEAP_GUARD = 64,            // past the heap's end, for a wrapped address's last bytes
	TICKS_PER_MS = 6000, TICKS_PER_FRAME = 100000,   // the clock: 60 frames a second come out whole
};

struct Vm;
struct Class;

struct Field {
	struct Class* owner;
	const char* name;           // names and descriptors are kept once each, so equal ones are the same pointer
	const char* desc;
	uint16_t flags, constant;   // (a static final's ConstantValue, by its constant's number)
	uint32_t at;                // a static's slot in statics, or where it is in the object
};

struct Handler { uint16_t start, end, target, type; const struct Class* class; };

// What a native method did
enum NativeDone {
	NATIVE_OK,                  // its result is in args
	NATIVE_THROW,               // the exception is in pending
	NATIVE_SWITCH,              // done, but its thread waits now
	NATIVE_RETRY,               // to be called again: when the thread runs next, or after the frame it pushed
	NATIVE_CALLED,              // done, and it pushed a frame to run next
};
typedef enum NativeDone (*Native)(struct Vm* vm, int32_t* args);

struct Method {
	struct Class* owner;
	const char* name;
	const char* desc;
	uint16_t flags, maxStack, maxLocals;
	uint8_t argSlots;           // this included
	char returns;               // the descriptor's letter
	bool checked, bad;
	bool plain;                 // checked, good, and only code to run: nothing to do before a call but the call
	int32_t index;              // its place in its class's table, -1 for one that isn't called through it
	uint32_t id;
	uint32_t codeLength;
	const uint8_t* original;    // as the class file has it
	uint8_t* code;              // as it runs: resolved instructions are rewritten in place
	uint16_t* depths;           // how much of the stack is in use before the instruction at each byte
	struct Handler* handlers;
	uint16_t handlerCount;
	uint16_t lineCount;
	const uint8_t* lines;
	Native native;
};

enum { NO_DEPTH = 0xFFFF };     // (in depths: no instruction starts here)

struct Const {
	uint8_t tag;
	bool resolved;
	union {
		struct { uint16_t a, b; };
		uint32_t at;            // a resolved static field's slot
	};
	union {
		int32_t i;
		int64_t l;
		const char* s;
		uint32_t type;
		uint32_t literal;
		struct Field* field;
		struct Method* method;
	} v;
};

struct Class {
	const char* name;           // as in the class file: java/lang/Object
	struct Class* super;
	struct Class** interfaces;  // all of them, its superclasses' and theirs too
	struct Const* constants;
	struct Field* fields;
	struct Method* methods;
	struct Method** table;      // what a virtual call reaches, by Method.index
	struct Method* initializer;
	uint32_t* refs;             // where the references are in an object
	uint32_t id, size, tableCount, refCount;
	uint16_t constantCount, interfaceCount, fieldCount, methodCount, flags, depth;
	bool library, hidden;       // hidden: part of the library, but not on this phone
	bool linked, linking, broken;
	bool throwable, weak;
	const uint8_t* file;
	uint32_t fileSize;
	const char* superName;
	const uint8_t* interfaceList;
	uint16_t directInterfaces;
	struct Class* next;         // (of a list made while loading)
};

enum ClassState { CLASS_NEW, CLASS_RUNNING, CLASS_READY, CLASS_FAILED };

enum ThreadState {
	THREAD_FREE, THREAD_READY,
	THREAD_SLEEPING,            // until wakeAt
	THREAD_WAITING,             // in wait(), until notified, or wakeAt when that isn't 0
	THREAD_BLOCKED,             // for on's lock
	THREAD_PARKED,              // until C code wakes it (vmUnpark), or wakeAt when that isn't 0
};

struct Thread {
	uint8_t state, priority, interrupted, wasInterrupted;
	uint32_t retake;            // after wait(): how many times to take on's lock again
	int32_t frame, sp;          // in its stack, sp for when it isn't running
	Ref object, on, thrown;     // thrown: to throw when it runs next
	uint32_t spare;             // (no gap for the compiler to leave as it was)
	int64_t wakeAt;             // in ticks, 0 for never
};

struct VmState {
	uint32_t magic, size;
	uint32_t program[2];        // what the class library and the game add up to
	uint32_t heapSize;
	int64_t startMs;            // the date and time the machine started at
	int64_t frames;             // run so far
	int32_t used;               // of this frame's time, in the budget's units
	int32_t budget;             // a frame's time, in the same
	int32_t slice, left;        // what the thread that runs was given, and has left
	int32_t cut;                // whether it was stopped in the middle of its work, and didn't give its turn up
	int32_t patience;           // the work it may still do before the others get their turn (vmPatience)
	int32_t current;            // the thread
	int32_t exited, exitCode;

	uint32_t heapTop, heapLow;  // nothing has ever been between these
	uint32_t at, end;           // the hole objects are being made in
	uint32_t holes;             // the rest, in order
	uint32_t inUse, collections;
	uint32_t smallHoles;        // the ones under the usual size, for when there's no other
	uint32_t collectAt;         // how much is in use when it's time to collect, even with room left
	uint32_t recentAt;          // how many it has made
	Ref recent[RECENT];
	Ref roots[VM_ROOTS];
	Ref pending;                // a native method's exception
	Ref interned;               // the strings intern() was given that aren't literals
	Ref arrayClasses;           // the Class objects of arrays
	uint32_t internedCount, arrayClassCount;

	struct Thread threads[VM_THREADS];
};

struct Symbol;
struct VmFile;

struct Vm {
	struct VmState* s;          // the block; the pointers below are into it
	size_t blockSize;
	int32_t* statics;
	Ref* literals;
	Ref* mirrors;               // each class's Class object
	uint8_t* classStates;
	uint8_t* classOwners;       // the thread that runs its initializer
	void* device;
	int32_t* stacks;
	uint8_t* starts;            // a bit for each 8 bytes of heap an object starts at
	uint8_t* heap;
	uint32_t mask;

	struct Class** classes;     // by number, to classMask; the ones past the last are Object
	uint32_t classCount, classMask;
	struct Method** methods;
	uint32_t methodCount;
	struct Field** staticRefs;
	uint32_t staticRefCount, staticCount, literalCount;
	const char** literalText;
	struct Class* object; struct Class* string; struct Class* classClass; struct Class* thread; struct Class* throwable;
	struct Method* run;
	uint32_t stringValue, stringOffset, stringCount, threadSlot, threadPriority, throwableMessage, throwableTrace, classType, weakReferent;

	struct Symbol* symbols; uint32_t symbolCount, symbolRoom;
	void* memory;               // everything the program is made of
	bool ownMaker;              // the game's copies of a phone maker's classes are used, not the library's
	struct VmFile* files; int fileCount;
	uint8_t* mark; uint32_t* markStack; size_t markCount, markRoom;
	struct { uint32_t type; const struct Method* wanted; struct Method* found; } interfaceCache[1024];
	char error[256];

	size_t deviceSize;
	bool asked;                 // the game names one of config's askedFor
	const char* const* rivals;  // packages of other makers' phones than the game's, NULL when it isn't for one maker's
	void* user;
	void* printUser;
	void (*print)(void* user, const char* text, size_t length);   // System.out and System.err
	const struct Class* threw;  // the exception the machine made last
	bool noneBlocked;           // no thread waits for a lock, for sure
	int told;                   // how many exceptions the program has had printed
	void (*log)(void* user, const char* text);                    // what went wrong, a line at a time
	const struct NativeName* natives[12];
	bool tracing;               // log every exception made, caught or not (for the test programs)
};

struct NativeName { const char* name; Native call; };   // "java/lang/Math.sin(D)D"; a list ends with NULL

// --- What the frontend and the tests use

// The machine for a game, NULL with error set when it can't start. The .jar's bytes are the caller's, kept
// until vmClose. heapSize is a power of two. main is a class with public static void main(String[]),
// or NULL to only load the program.
struct VmConfig {
	const uint8_t* jar;
	size_t jarSize;
	uint32_t heapSize;
	int64_t startMs;
	const char* main;
	const char* argument;
	const char* const* askedFor;   // whether the game names any of these classes is in the machine's asked; ends with a NULL, or NULL for none
	const char* const* ofMaker;    // when the game names any class in these packages, it finds none by name (Class.forName) in
	const char* const* rivals;     // these: a phone had the one maker's classes, and games ask to know which phone it is
	const struct NativeName* const* natives;   // more native methods for the library, lists ending with a NULL one
	size_t deviceSize;          // of the machine around this one: vm->device, a part of the block
	const char* const* moreFor;  // for a game that names any of these classes it's moreSize bigger, or NULL for none
	size_t moreSize;
	void* user;                 // vm->user
	void* printUser;            // print's and log's
	void (*print)(void* user, const char* text, size_t length);
	void (*log)(void* user, const char* text);
};
struct Vm* vmOpen(const struct VmConfig* config, char* error, size_t errorSize);
void vmClose(struct Vm* vm);
// A 60th of a second, with budget units of the machine's work in it (about a byte of bytecode each)
void vmFrame(struct Vm* vm, int32_t budget);
// Something is about to be told to the program, as a key. A thread in the middle of its work goes on until it gives up its
// turn, or for a frame at most, before the others hear of it
void vmPatience(struct Vm* vm);
bool vmRunning(const struct Vm* vm);
// A save state always has the same size, for the same game and settings, and bytes, for the same run
size_t vmStateSize(const struct Vm* vm);
void vmSave(const struct Vm* vm, void* data);
bool vmLoad(struct Vm* vm, const void* data, size_t size);
// A file in the .jar (or a class of the library's), in memory that's vmClose's to free
const uint8_t* vmResource(struct Vm* vm, const char* name, size_t* size);
int vmResourceIndex(struct Vm* vm, const char* name);
int vmResourceLike(const struct Vm* vm, const char* name);

#endif
