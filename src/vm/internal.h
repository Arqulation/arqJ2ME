/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef ARQ_J2ME_INTERNAL_H
#define ARQ_J2ME_INTERNAL_H

#include "vm.h"

#include <stdarg.h>

// --- The heap (heap.c)

static inline uint8_t* heapAt(const struct Vm* vm, uint32_t at) { return vm->heap + (at & vm->mask); }
static inline uint32_t get32(const struct Vm* vm, uint32_t at) { uint32_t v; memcpy(&v, heapAt(vm, at), 4); return v; }
static inline void put32(struct Vm* vm, uint32_t at, uint32_t v) { memcpy(heapAt(vm, at), &v, 4); }
static inline int64_t get64(const struct Vm* vm, uint32_t at) { int64_t v; memcpy(&v, heapAt(vm, at), 8); return v; }
static inline void put64(struct Vm* vm, uint32_t at, int64_t v) { memcpy(heapAt(vm, at), &v, 8); }
static inline int64_t slot64(const int32_t* slot) { int64_t v; memcpy(&v, slot, 8); return v; }
static inline void setSlot64(int32_t* slot, int64_t v) { memcpy(slot, &v, 8); }
static inline double slotDouble(const int32_t* slot) { double v; memcpy(&v, slot, 8); return v; }
static inline float slotFloat(int32_t slot) { float v; memcpy(&v, &slot, 4); return v; }
// Not-a-number has one form here, whatever the host's processor makes
static inline void setSlotDouble(int32_t* slot, double v) {
	if (v != v) {
		setSlot64(slot, 0x7FF8000000000000);
	} else {
		memcpy(slot, &v, 8);
	}
}
static inline int32_t floatSlot(float v) { int32_t s; memcpy(&s, &v, 4); return v != v ? 0x7FC00000 : s; }

static inline uint32_t typeOf(const struct Vm* vm, Ref ref) { return get32(vm, ref); }
// An object's class; an array's is Object's
static inline struct Class* classOfType(const struct Vm* vm, uint32_t type) {
	return type >> 16 ? vm->object : vm->classes[type & vm->classMask];
}
static inline int elementSize(uint32_t type) {   // of an array of this type
	static const uint8_t sizes[FIRST_CLASS] = { 4, 1, 2, 4, 8, 1, 2, 4, 8, 4, 4, 4, 4, 4, 4, 4 };
	return TYPE_DIMS(type) != 1 || TYPE_ID(type) >= FIRST_CLASS ? 4 : sizes[TYPE_ID(type)];
}
static inline uint32_t arrayLength(const struct Vm* vm, Ref array) { return get32(vm, array + 8); }
// An array's elements, and how many there are in the heap whatever its length says
uint8_t* arrayData(const struct Vm* vm, Ref array, uint32_t* length);

// New objects, zeroed; 0 with OutOfMemoryError pending when there's no room. Safe from the collector until
// the native method is over or RECENT more are made, so what's kept longer is stored in an object, an argument
// or a root.
Ref newObject(struct Vm* vm, const struct Class* c);
Ref newArray(struct Vm* vm, uint32_t type, int32_t length);
void collect(struct Vm* vm);
void collectAsked(struct Vm* vm);
uint32_t freeMemory(const struct Vm* vm);
void heapReset(struct Vm* vm);

// --- Classes (load.c, link.c)

const char* symbol(struct Vm* vm, const char* text, size_t length);
const char* standardName(struct Vm* vm, const char* text, size_t length);
const char* findSymbol(const struct Vm* vm, const char* text, size_t length);
void* vmAlloc(struct Vm* vm, size_t size);   // zeroed, until vmClose
bool loadProgram(struct Vm* vm, const struct VmConfig* config);
void freeProgram(struct Vm* vm);
struct Class* findClass(const struct Vm* vm, const char* name);
// The type a name in a class file's constant means: a class's, or an array's descriptor
uint32_t findType(const struct Vm* vm, const char* name, size_t length);
struct Method* findMethod(const struct Class* c, const char* name, const char* desc);   // (both symbols)
struct Method* findMethodText(const struct Vm* vm, const struct Class* c, const char* name, const char* desc);
struct Field* findField(const struct Class* c, const char* name, const char* desc);
bool isSubclass(const struct Class* c, const struct Class* of);
bool isAssignable(const struct Vm* vm, uint32_t type, uint32_t to);
void typeName(const struct Vm* vm, uint32_t type, char* text, size_t size);   // as Class.getName has it
bool checkMethod(struct Vm* vm, struct Method* m);   // before it first runs; false when its code can't be right

int32_t literalNumber(const struct Vm* vm, const char* text, size_t length);   // the constant of this text, or -1
const uint8_t* resourceData(const struct Vm* vm, int index, size_t* size);     // the game's file of that number, or NULL

extern const uint8_t libraryJar[];
extern const size_t librarySize;
extern const struct NativeName langNatives[], ioNatives[];

// --- Threads (threads.c)

enum { FRAME_METHOD, FRAME_PREVIOUS, FRAME_PC, FRAME_LOCK, FRAME_CLASS, FRAME_SLOTS };   // (FRAME_CLASS: it initializes this one)

static inline int32_t* stackOf(const struct Vm* vm, int thread) { return vm->stacks + (size_t) thread * STACK_SLOTS; }
static inline struct Thread* currentThread(const struct Vm* vm) { return &vm->s->threads[vm->s->current]; }
int64_t now(const struct Vm* vm);   // in ticks since the start
int64_t nowMs(const struct Vm* vm);
int startThread(struct Vm* vm, Ref object, const struct Method* m, int priority);   // with object as its first argument; -1: too many
// A frame for m on the thread's stack, whose arguments are its top slots; false: StackOverflowError is pending
bool pushFrame(struct Vm* vm, struct Thread* t, const struct Method* m, Ref lock);
void endThread(struct Vm* vm, struct Thread* t);
bool lockObject(struct Vm* vm, Ref object);         // for the current thread; false: it's another's
bool unlockObject(struct Vm* vm, Ref object);       // false: it isn't the thread's
bool ownsLock(const struct Vm* vm, Ref object);
void blockOn(struct Vm* vm, Ref object);
enum NativeDone waitOn(struct Vm* vm, Ref object, int64_t ms);
void notifyOn(struct Vm* vm, Ref object, bool all);
void wakeThread(struct Vm* vm, struct Thread* t);
void interpret(struct Vm* vm);   // the current thread, until its slice is over or it waits (interpret.c)

enum InitDone { INIT_READY, INIT_PUSHED, INIT_WAIT, INIT_THROW };
enum InitDone initClass(struct Vm* vm, struct Class* c);

// --- Exceptions and strings (support.c)

// Leaves the exception in pending; text may be NULL
enum NativeDone throwNew(struct Vm* vm, const char* class, const char* format, ...) __attribute__((format(printf, 3, 4)));
bool makeSpares(struct Vm* vm);
void fillTrace(struct Vm* vm, Ref throwable);
void traceThrown(struct Vm* vm, Ref thrown);
void describeThrowable(struct Vm* vm, Ref throwable, void (*line)(struct Vm*, const char*));
Ref newString(struct Vm* vm, const uint16_t* chars, uint32_t length);
Ref newStringUtf(struct Vm* vm, const char* text);   // the class file's UTF-8
Ref literal(struct Vm* vm, uint32_t index);
Ref internString(struct Vm* vm, Ref string);
const uint16_t* stringChars(const struct Vm* vm, Ref string, uint32_t* length);
size_t stringText(const struct Vm* vm, Ref string, char* text, size_t size);   // as UTF-8, ended with a 0
Ref mirrorOf(struct Vm* vm, uint32_t type);
void vmLog(struct Vm* vm, const char* format, ...) __attribute__((format(printf, 2, 3)));

// --- Numbers (numbers.c): the same on every host, with no use of its math library

double mathSin(double x);
double mathCos(double x);
double mathTan(double x);
size_t formatDouble(double v, bool single, char* text);   // as Java's toString; text holds 32
bool parseDouble(const char* text, size_t length, bool single, double* v);

#endif
