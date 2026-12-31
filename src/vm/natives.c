/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The class library's native methods for java.lang and java.io. args are the method's, this first when it has
// one, and its result goes where they were.

#include "internal.h"

#include <math.h>
#include <stdlib.h>

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

// --- Object

NATIVE(objectGetClass) {
	Ref const mirror = mirrorOf(vm, typeOf(vm, REF(0)));
	args[0] = (int32_t) mirror;
	return mirror ? NATIVE_OK : NATIVE_THROW;
}
// (Objects never move)
NATIVE(objectHash) { args[0] = args[0] ? (int32_t) ((uint32_t) args[0] >> 3) : 0; return NATIVE_OK; }
NATIVE(objectWait) { return waitOn(vm, REF(0), slot64(&args[1])); }

static enum NativeDone notify(struct Vm* vm, Ref object, bool all) {
	if (!ownsLock(vm, object)) {
		return throwNew(vm, "java/lang/IllegalMonitorStateException", NULL);
	}
	notifyOn(vm, object, all);
	return NATIVE_OK;
}
NATIVE(objectNotify) { return notify(vm, REF(0), false); }
NATIVE(objectNotifyAll) { return notify(vm, REF(0), true); }

// --- Class

static uint32_t mirrorType(const struct Vm* vm, Ref mirror) { return get32(vm, mirror + vm->classType); }

NATIVE(classForName) {
	NOT_NULL(args[0]);
	char name[512];
	size_t const length = stringText(vm, REF(0), name, sizeof(name));
	for (char* c = name; *c; c++) {
		*c = *c == '.' ? '/' : *c == '/' ? '.' : *c;
	}
	const char* const known = standardName(vm, name, length);
	uint32_t type = known ? findType(vm, known, strlen(known)) : TYPE_NONE;
	for (const char* const* r = vm->rivals; r && *r && type != TYPE_NONE; r++) {
		type = strncmp(known, *r, strlen(*r)) || !vm->classes[TYPE_ID(type)]->library ? type : TYPE_NONE;
	}
	if (type == TYPE_NONE) {
		stringText(vm, REF(0), name, sizeof(name));
		return throwNew(vm, "java/lang/ClassNotFoundException", "%s", name);
	}
	if (!TYPE_DIMS(type)) {
		switch (initClass(vm, vm->classes[TYPE_ID(type)])) {
		case INIT_READY: break;
		case INIT_THROW: return NATIVE_THROW;
		default: return NATIVE_RETRY;
		}
	}
	args[0] = (int32_t) mirrorOf(vm, type);
	return args[0] ? NATIVE_OK : NATIVE_THROW;
}

NATIVE(classNewInstance) {
	uint32_t const type = mirrorType(vm, REF(0));
	struct Class* const c = classOfType(vm, type);
	struct Method* const m = findMethodText(vm, c, "<init>", "()V");
	if (type >> 16 || TYPE_ID(type) < FIRST_CLASS || (c->flags & (ACC_ABSTRACT | ACC_INTERFACE)) || !m || m->owner != c ||
		(m->flags & ACC_STATIC)) {
		return throwNew(vm, "java/lang/InstantiationException", "%s", c->name);
	}
	switch (initClass(vm, c)) {
	case INIT_READY: break;
	case INIT_THROW: return NATIVE_THROW;
	default: return NATIVE_RETRY;
	}
	if (!checkMethod(vm, m)) {
		return throwNew(vm, "java/lang/VerifyError", "%s", c->name);
	}
	Ref const made = newObject(vm, c);
	if (!made) {
		return NATIVE_THROW;
	}
	// The result, and over it the constructor's argument (there's room: a frame's own words come after)
	struct Thread* const t = currentThread(vm);
	if (args + 2 + m->maxLocals + FRAME_SLOTS + m->maxStack > stackOf(vm, vm->s->current) + STACK_SLOTS) {
		return throwNew(vm, "java/lang/StackOverflowError", NULL);
	}
	args[0] = args[1] = (int32_t) made;
	t->sp++;
	return pushFrame(vm, t, m, 0) ? NATIVE_CALLED : NATIVE_THROW;
}

NATIVE(classGetName) {
	char name[512];
	typeName(vm, mirrorType(vm, REF(0)), name, sizeof(name));
	args[0] = (int32_t) newStringUtf(vm, name);
	return args[0] ? NATIVE_OK : NATIVE_THROW;
}
NATIVE(classIsInstance) {
	args[0] = args[1] && isAssignable(vm, typeOf(vm, REF(1)), mirrorType(vm, REF(0)));
	return NATIVE_OK;
}
NATIVE(classIsAssignableFrom) {
	NOT_NULL(args[1]);
	args[0] = isAssignable(vm, mirrorType(vm, REF(1)), mirrorType(vm, REF(0)));
	return NATIVE_OK;
}
NATIVE(classIsInterface) {
	uint32_t const type = mirrorType(vm, REF(0));
	args[0] = !(type >> 16) && TYPE_ID(type) >= FIRST_CLASS && (classOfType(vm, type)->flags & ACC_INTERFACE);
	return NATIVE_OK;
}

// --- System and Runtime

NATIVE(systemArraycopy) {
	Ref const from = REF(0), to = REF(2);
	NOT_NULL(from && to);
	uint32_t const type = typeOf(vm, from), toType = typeOf(vm, to);
	bool const refs = TYPE_DIMS(type) > 1 || TYPE_ID(type) >= FIRST_CLASS;
	bool const toRefs = TYPE_DIMS(toType) > 1 || TYPE_ID(toType) >= FIRST_CLASS;
	if (!TYPE_DIMS(type) || !TYPE_DIMS(toType) || refs != toRefs || (!refs && type != toType)) {
		return throwNew(vm, "java/lang/ArrayStoreException", NULL);
	}
	uint32_t length, toLength;
	uint8_t* const source = arrayData(vm, from, &length);
	uint8_t* const target = arrayData(vm, to, &toLength);
	int64_t const at = args[1], toAt = args[3], count = args[4];
	if (at < 0 || toAt < 0 || count < 0 || at + count > length || toAt + count > toLength) {
		return throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
	}
	size_t const size = (size_t) elementSize(type);
	vm->s->left -= (int32_t) ((size_t) count * size >> 3);
	if (refs && !isAssignable(vm, type, toType)) {
		for (int64_t i = 0; i < count; i++) {
			uint32_t v;
			memcpy(&v, source + (at + i) * 4, 4);
			if (v && !isAssignable(vm, typeOf(vm, v), toType - TYPE(0, 1))) {
				return throwNew(vm, "java/lang/ArrayStoreException", NULL);
			}
			memcpy(target + (toAt + i) * 4, &v, 4);
		}
		return NATIVE_OK;
	}
	memmove(target + (size_t) toAt * size, source + (size_t) at * size, (size_t) count * size);
	return NATIVE_OK;
}
NATIVE(systemTime) { setSlot64(args, nowMs(vm)); return NATIVE_OK; }
NATIVE(systemExit) {
	vm->s->exited = 1;
	vm->s->exitCode = args[0];
	currentThread(vm)->state = THREAD_PARKED;
	currentThread(vm)->on = (Ref) ~0u;
	return NATIVE_SWITCH;
}
NATIVE(systemGc) { collectAsked(vm); return NATIVE_OK; }
// Less than there is: 6 MB of 16. A few games stop when a phone says it has more than any had then, to keep off emulators
static int64_t asPhones(uint32_t bytes) { return (int64_t) bytes * 3 / 8; }
NATIVE(runtimeFree) { setSlot64(args, asPhones(freeMemory(vm))); return NATIVE_OK; }
NATIVE(runtimeTotal) { setSlot64(args, asPhones(vm->s->heapSize)); return NATIVE_OK; }

// --- Thread

NATIVE(threadCurrent) {
	struct Thread* const t = currentThread(vm);
	if (!t->object) {
		// The first thread, which no Java code made
		Ref const made = newObject(vm, vm->thread);
		if (!made) {
			return NATIVE_THROW;
		}
		put32(vm, made + vm->threadSlot, (uint32_t) vm->s->current + 1);
		put32(vm, made + vm->threadPriority, t->priority);
		t->object = made;
	}
	args[0] = (int32_t) t->object;
	return NATIVE_OK;
}

// The thread an object is, NULL when it hasn't started or has ended. Its slot field has the number from 1.
static struct Thread* threadOf(const struct Vm* vm, Ref object) {
	uint32_t const n = get32(vm, object + vm->threadSlot) - 1;
	return n < VM_THREADS && vm->s->threads[n].state != THREAD_FREE && vm->s->threads[n].object == object ? &vm->s->threads[n] : NULL;
}

static int priorityOf(const struct Vm* vm, Ref object) {
	int32_t const p = (int32_t) get32(vm, object + vm->threadPriority);
	return p < 1 ? 1 : p > 10 ? 10 : p;
}

NATIVE(threadStart) {
	if (get32(vm, REF(0) + vm->threadSlot)) {
		return throwNew(vm, "java/lang/IllegalThreadStateException", NULL);
	}
	int const n = startThread(vm, REF(0), vm->run, priorityOf(vm, REF(0)));
	if (n < 0) {
		return throwNew(vm, "java/lang/OutOfMemoryError", NULL);
	}
	put32(vm, REF(0) + vm->threadSlot, (uint32_t) n + 1);
	return NATIVE_OK;
}
NATIVE(threadAlive) { args[0] = threadOf(vm, REF(0)) != NULL; return NATIVE_OK; }
NATIVE(threadPriority) {
	struct Thread* const t = threadOf(vm, REF(0));
	if (t) {
		t->priority = (uint8_t) priorityOf(vm, REF(0));
	}
	return NATIVE_OK;
}
NATIVE(threadSleep) {
	struct Thread* const t = currentThread(vm);
	int64_t const ms = slot64(args);
	if (ms < 0) {
		return throwNew(vm, "java/lang/IllegalArgumentException", NULL);
	}
	if (t->interrupted) {
		t->interrupted = 0;
		return throwNew(vm, "java/lang/InterruptedException", NULL);
	}
	if (!ms) {
		vm->s->left = vm->s->cut = 0;
		return NATIVE_OK;
	}
	t->state = THREAD_SLEEPING;
	t->wakeAt = now(vm) + (ms < INT64_MAX / TICKS_PER_MS / 2 ? ms * TICKS_PER_MS : INT64_MAX / 2);
	return NATIVE_SWITCH;
}
// The rest of its turn goes to the others (and the time with it, when there are none)
NATIVE(threadYield) { vm->s->left = vm->s->cut = 0; return NATIVE_OK; }
NATIVE(threadInterrupt) {
	struct Thread* const t = threadOf(vm, REF(0));
	if (t) {
		t->interrupted = 1;
		if (t->state == THREAD_SLEEPING || t->state == THREAD_WAITING) {
			t->wasInterrupted = 1;
			wakeThread(vm, t);
		}
	}
	return NATIVE_OK;
}
NATIVE(threadCount) {
	int n = 0;
	for (int i = 0; i < VM_THREADS; i++) {
		n += vm->s->threads[i].state != THREAD_FREE;
	}
	args[0] = n;
	return NATIVE_OK;
}

// --- Throwable

NATIVE(throwableFill) { fillTrace(vm, REF(0)); traceThrown(vm, REF(0)); return NATIVE_OK; }
static void printLine(struct Vm* vm, const char* line) {
	if (vm->print) {
		vm->print(vm->printUser, line, strlen(line));
		vm->print(vm->printUser, "\n", 1);
	}
}
enum { MOST_TOLD = 200 };
NATIVE(throwablePrint) {
	// (Some print the same few every frame, which takes far longer than their game does)
	if (vm->print && vm->told < MOST_TOLD) {
		describeThrowable(vm, REF(0), printLine);
		if (++vm->told == MOST_TOLD) {
			printLine(vm, "(that was the last exception shown)");
		}
	}
	return NATIVE_OK;
}

// --- String

NATIVE(stringCharAt) {
	uint32_t length;
	const uint16_t* const chars = stringChars(vm, REF(0), &length);
	if ((uint32_t) args[1] >= length) {
		return throwNew(vm, "java/lang/StringIndexOutOfBoundsException", "%d", args[1]);
	}
	args[0] = chars[args[1]];
	return NATIVE_OK;
}
NATIVE(stringHashCode) {
	uint32_t length, h = 0;
	const uint16_t* const chars = stringChars(vm, REF(0), &length);
	for (uint32_t i = 0; i < length; i++) {
		h = h * 31 + chars[i];
	}
	vm->s->left -= (int32_t) (length >> 1);
	args[0] = (int32_t) h;
	return NATIVE_OK;
}
NATIVE(stringEquals) {
	bool same = args[0] == args[1];
	if (!same && args[1] && typeOf(vm, REF(1)) == TYPE(vm->string->id, 0)) {
		uint32_t m, n;
		const uint16_t* const a = stringChars(vm, REF(0), &m);
		const uint16_t* const b = stringChars(vm, REF(1), &n);
		same = m == n && !memcmp(a, b, n * 2);
		vm->s->left -= m == n ? (int32_t) (n >> 2) : 0;
	}
	args[0] = same;
	return NATIVE_OK;
}
NATIVE(stringCompare) {
	NOT_NULL(args[1]);
	uint32_t m, n, i = 0;
	const uint16_t* const a = stringChars(vm, REF(0), &m);
	const uint16_t* const b = stringChars(vm, REF(1), &n);
	while (i < m && i < n && a[i] == b[i]) {
		i++;
	}
	vm->s->left -= (int32_t) (i >> 1);
	args[0] = i < m && i < n ? a[i] - b[i] : (int32_t) (m - n);
	return NATIVE_OK;
}
// The letters of encodings that need a table: "which" counts the one-byte ones first
#include "vm/codepages.inc"
enum { SINGLES = sizeof(singles) / sizeof(*singles), DOUBLES = sizeof(doubles) / sizeof(*doubles) };

NATIVE(encodingLetter) {
	int32_t const which = args[0], code = args[1];
	int32_t c = 0;
	if (which >= 0 && which < SINGLES) {
		c = code >= 128 && code < 256 ? singles[which][code - 128] : 0;
	} else if (which >= SINGLES && which < SINGLES + DOUBLES) {
		int const a = code >> 8, b = code & 255;
		c = a >= 0x81 && a < 0xFF && b >= 0x40 && b < 0xFF ? doubles[which - SINGLES][(a - 0x81) * 191 + b - 0x40] : 0;
	}
	args[0] = c;
	return NATIVE_OK;
}

// The other way: a letter's byte or bytes, 0 for one it hasn't
NATIVE(encodingCode) {
	int32_t const which = args[0], c = args[1];
	int32_t code = 0;
	if (c && which >= 0 && which < SINGLES) {
		for (int i = 0; i < 128 && !code; i++) {
			code = singles[which][i] == c ? 128 + i : 0;
		}
	} else if (c && which >= SINGLES && which < SINGLES + DOUBLES) {
		for (int i = 0; i < 126 * 191 && !code; i++) {
			code = doubles[which - SINGLES][i] == c ? (0x81 + i / 191) << 8 | (0x40 + i % 191) : 0;
		}
		vm->s->left -= 2000;
	}
	args[0] = code;
	return NATIVE_OK;
}

NATIVE(stringIndexOf) {
	uint32_t length;
	const uint16_t* const chars = stringChars(vm, REF(0), &length);
	uint32_t i = args[2] < 0 ? 0 : (uint32_t) args[2];
	while (i < length && chars[i] != (uint32_t) args[1]) {
		i++;
	}
	vm->s->left -= (int32_t) (length >> 1);
	args[0] = i < length ? (int32_t) i : -1;
	return NATIVE_OK;
}
NATIVE(stringIndexOfString) {
	NOT_NULL(args[1]);
	uint32_t m, n;
	const uint16_t* const a = stringChars(vm, REF(0), &m);
	const uint16_t* const b = stringChars(vm, REF(1), &n);
	uint32_t i = args[2] < 0 ? 0 : (uint32_t) args[2] > m ? m : (uint32_t) args[2];
	uint32_t const from = i;
	while (i + n <= m && memcmp(a + i, b, n * 2)) {
		i++;
	}
	vm->s->left -= (int32_t) (i - from);
	args[0] = i + n <= m ? (int32_t) i : -1;
	return NATIVE_OK;
}
NATIVE(stringIntern) {
	args[0] = (int32_t) internString(vm, REF(0));
	return args[0] ? NATIVE_OK : NATIVE_THROW;
}

// Capitals: Latin with its accents, Greek and Cyrillic
static unsigned lower(unsigned c) {
	return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 :
		(c >= 0x100 && c <= 0x137 && c != 0x130 && c != 0x131) || (c >= 0x14A && c <= 0x177) || (c >= 0x460 && c <= 0x481) || (c >= 0x490 && c <= 0x4BF) ? c | 1 :
		(c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E) ? c + (c & 1) :
		c == 0x130 ? 'i' : c == 0x178 ? 0xFF : c >= 0x391 && c <= 0x3AB && c != 0x3A2 ? c + 32 :
		c == 0x386 ? 0x3AC : c >= 0x388 && c <= 0x38A ? c + 37 : c == 0x38C ? 0x3CC : c == 0x38E || c == 0x38F ? c + 63 :
		c >= 0x400 && c <= 0x40F ? c + 80 : c >= 0x410 && c <= 0x42F ? c + 32 : c;
}
static unsigned upper(unsigned c) {
	return (c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 :
		(c >= 0x100 && c <= 0x137 && c != 0x130 && c != 0x131) || (c >= 0x14A && c <= 0x177) || (c >= 0x460 && c <= 0x481) || (c >= 0x490 && c <= 0x4BF) ? c & ~1u :
		(c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E) ? c - !(c & 1) :
		c == 0x131 ? 'I' : c == 0xB5 ? 0x39C : c == 0xFF ? 0x178 : c >= 0x3B1 && c <= 0x3CB && c != 0x3C2 ? c - 32 : c == 0x3C2 ? 0x3A3 :
		c == 0x3AC ? 0x386 : c >= 0x3AD && c <= 0x3AF ? c - 37 : c == 0x3CC ? 0x38C : c == 0x3CD || c == 0x3CE ? c - 63 :
		c >= 0x450 && c <= 0x45F ? c - 80 : c >= 0x430 && c <= 0x44F ? c - 32 : c;
}
NATIVE(characterLower) { args[0] = (int32_t) lower((uint16_t) args[0]); return NATIVE_OK; }
NATIVE(characterUpper) { args[0] = (int32_t) upper((uint16_t) args[0]); return NATIVE_OK; }

// --- Numbers

NATIVE(sameBits) { (void) vm, (void) args; return NATIVE_OK; }
NATIVE(floatFromBits) { args[0] = floatSlot(slotFloat(args[0])); return NATIVE_OK; }
NATIVE(doubleFromBits) { setSlotDouble(args, slotDouble(args)); return NATIVE_OK; }
static enum NativeDone numberText(struct Vm* vm, int32_t* args, double v, bool single) {
	char text[40];
	formatDouble(v, single, text);
	vm->s->left -= 200;
	args[0] = (int32_t) newStringUtf(vm, text);
	return args[0] ? NATIVE_OK : NATIVE_THROW;
}
NATIVE(floatToString) { return numberText(vm, args, slotFloat(args[0]), true); }
NATIVE(doubleToString) { return numberText(vm, args, slotDouble(args), false); }
static enum NativeDone parse(struct Vm* vm, Ref string, bool single, double* v) {
	NOT_NULL(string);
	char text[1200];
	size_t const length = stringText(vm, string, text, sizeof(text));
	vm->s->left -= 200;
	return parseDouble(text, length, single, v) ? NATIVE_OK : throwNew(vm, "java/lang/NumberFormatException", "%.80s", text);
}
NATIVE(floatParse) {
	double v = 0;
	enum NativeDone const done = parse(vm, REF(0), true, &v);
	args[0] = done == NATIVE_OK ? floatSlot((float) v) : args[0];
	return done;
}
NATIVE(doubleParse) {
	double v = 0;
	enum NativeDone const done = parse(vm, REF(0), false, &v);
	if (done == NATIVE_OK) {
		setSlotDouble(args, v);
	}
	return done;
}
#define MATH(name, call) NATIVE(name) { (void) vm; double const v = slotDouble(args); setSlotDouble(args, call); return NATIVE_OK; }
MATH(mathSinNative, mathSin(v))
MATH(mathCosNative, mathCos(v))
MATH(mathTanNative, mathTan(v))
MATH(mathSqrt, sqrt(v))
MATH(mathCeil, ceil(v))
MATH(mathFloor, floor(v))

const struct NativeName langNatives[] = {
	{ "java/lang/Object.getClass()Ljava/lang/Class;", objectGetClass },
	{ "java/lang/Object.hashCode()I", objectHash },
	{ "java/lang/Object.wait0(J)V", objectWait },
	{ "java/lang/Object.notify()V", objectNotify },
	{ "java/lang/Object.notifyAll()V", objectNotifyAll },
	{ "java/lang/Class.forName(Ljava/lang/String;)Ljava/lang/Class;", classForName },
	{ "java/lang/Class.newInstance()Ljava/lang/Object;", classNewInstance },
	{ "java/lang/Class.getName()Ljava/lang/String;", classGetName },
	{ "java/lang/Class.isInstance(Ljava/lang/Object;)Z", classIsInstance },
	{ "java/lang/Class.isAssignableFrom(Ljava/lang/Class;)Z", classIsAssignableFrom },
	{ "java/lang/Class.isInterface()Z", classIsInterface },
	{ "java/lang/System.arraycopy(Ljava/lang/Object;ILjava/lang/Object;II)V", systemArraycopy },
	{ "java/lang/System.currentTimeMillis()J", systemTime },
	{ "java/lang/System.identityHashCode(Ljava/lang/Object;)I", objectHash },
	{ "java/lang/System.exit(I)V", systemExit },
	{ "java/lang/System.gc()V", systemGc },
	{ "java/lang/Runtime.gc()V", systemGc },
	{ "java/lang/Runtime.freeMemory()J", runtimeFree },
	{ "java/lang/Runtime.totalMemory()J", runtimeTotal },
	{ "java/lang/Thread.currentThread()Ljava/lang/Thread;", threadCurrent },
	{ "java/lang/Thread.start()V", threadStart },
	{ "java/lang/Thread.isAlive()Z", threadAlive },
	{ "java/lang/Thread.changed()V", threadPriority },
	{ "java/lang/Thread.sleep(J)V", threadSleep },
	{ "java/lang/Thread.yield()V", threadYield },
	{ "java/lang/Thread.interrupt()V", threadInterrupt },
	{ "java/lang/Thread.activeCount()I", threadCount },
	{ "java/lang/Throwable.fill()V", throwableFill },
	{ "java/lang/Throwable.printStackTrace()V", throwablePrint },
	{ "java/lang/String.charAt(I)C", stringCharAt },
	{ "java/lang/String.hashCode()I", stringHashCode },
	{ "java/lang/String.equals(Ljava/lang/Object;)Z", stringEquals },
	{ "java/lang/String.compareTo(Ljava/lang/String;)I", stringCompare },
	{ "java/lang/String.indexOf(II)I", stringIndexOf },
	{ "java/lang/String.indexOf(Ljava/lang/String;I)I", stringIndexOfString },
	{ "java/lang/String.intern()Ljava/lang/String;", stringIntern },
	{ "java/lang/Character.toLowerCase(C)C", characterLower },
	{ "java/lang/Character.toUpperCase(C)C", characterUpper },
	{ "java/lang/Float.floatToIntBits(F)I", sameBits },
	{ "java/lang/Float.intBitsToFloat(I)F", floatFromBits },
	{ "java/lang/Float.toString(F)Ljava/lang/String;", floatToString },
	{ "java/lang/Float.parseFloat(Ljava/lang/String;)F", floatParse },
	{ "java/lang/Double.doubleToLongBits(D)J", sameBits },
	{ "java/lang/Double.longBitsToDouble(J)D", doubleFromBits },
	{ "java/lang/Double.toString(D)Ljava/lang/String;", doubleToString },
	{ "java/lang/Double.parseDouble(Ljava/lang/String;)D", doubleParse },
	{ "java/lang/Math.sin(D)D", mathSinNative },
	{ "java/lang/Math.cos(D)D", mathCosNative },
	{ "java/lang/Math.tan(D)D", mathTanNative },
	{ "java/lang/Math.sqrt(D)D", mathSqrt },
	{ "java/lang/Math.ceil(D)D", mathCeil },
	{ "java/lang/Math.floor(D)D", mathFloor },
	{ NULL, NULL },
};

// --- java.io: what System.out prints, and the game's own files

// The part of a byte array a call means; NULL with the exception pending when there's no such part
static uint8_t* bytesOf(struct Vm* vm, Ref array, int32_t offset, int32_t count) {
	if (!array) {
		throwNew(vm, "java/lang/NullPointerException", NULL);
		return NULL;
	}
	uint32_t length;
	uint8_t* const data = arrayData(vm, array, &length);
	if (offset < 0 || count < 0 || (int64_t) offset + count > length) {
		throwNew(vm, "java/lang/ArrayIndexOutOfBoundsException", NULL);
		return NULL;
	}
	return data + offset;
}

NATIVE(consoleWrite) {
	const uint8_t* const data = bytesOf(vm, REF(1), args[2], args[3]);
	if (!data) {
		return NATIVE_THROW;
	}
	if (vm->print) {
		vm->print(vm->printUser, (const char*) data, (size_t) args[3]);
	}
	return NATIVE_OK;
}
NATIVE(resourceFind) {
	NOT_NULL(args[0]);
	char name[1024];
	stringText(vm, REF(0), name, sizeof(name));
	size_t to = 0;   // (some games write two slashes, in front or between)
	for (size_t at = 0; name[at]; at++) {
		if (name[at] != '/' || (to && name[to - 1] != '/')) {
			name[to++] = name[at];
		}
	}
	name[to] = 0;
	args[0] = vmResourceIndex(vm, name);
	args[0] = args[0] < 0 ? vmResourceLike(vm, name) : args[0];
	return NATIVE_OK;
}
NATIVE(resourceSize) {
	size_t size = 0;
	args[0] = resourceData(vm, args[0], &size) ? (int32_t) size : -1;
	return NATIVE_OK;
}
NATIVE(resourceRead) {   // (which, from, into, offset, count)
	size_t size = 0;
	const uint8_t* const from = resourceData(vm, args[0], &size);
	uint8_t* const to = bytesOf(vm, REF(2), args[3], args[4]);
	if (!to) {
		return NATIVE_THROW;
	}
	if (from && args[1] >= 0 && (size_t) args[1] <= size && (size_t) args[4] <= size - (size_t) args[1]) {
		memcpy(to, from + args[1], (size_t) args[4]);
		vm->s->left -= args[4] >> 3;
	}
	return NATIVE_OK;
}

const struct NativeName ioNatives[] = {
	{ "arq/Console.write([BII)V", consoleWrite },
	{ "arq/Encoding.letter(II)I", encodingLetter },
	{ "arq/Encoding.code(II)I", encodingCode },
	{ "arq/Resource.find(Ljava/lang/String;)I", resourceFind },
	{ "arq/Resource.size(I)I", resourceSize },
	{ "arq/Resource.copy(II[BII)V", resourceRead },
	{ NULL, NULL },
};
