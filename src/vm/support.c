/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// What the interpreter and the native methods share: making exceptions, strings and Class objects.

#include "internal.h"

#include <stdio.h>
#include <stdlib.h>

enum { TRACE = 12, ROOT_NO_MEMORY = 1 };

void vmLog(struct Vm* vm, const char* format, ...) {
	char line[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	if (vm->log) {
		vm->log(vm->printUser, line);
	}
}

// --- Exceptions

static void logThrown(struct Vm* vm, const char* line) { vmLog(vm, "%s", line); }
void traceThrown(struct Vm* vm, Ref thrown) {
	if (vm->tracing) {
		describeThrowable(vm, thrown, logThrown);
	}
}

enum NativeDone throwNew(struct Vm* vm, const char* class, const char* format, ...) {
	struct VmState* const s = vm->s;
	char text[512] = "";
	if (format) {
		va_list args;
		va_start(args, format);
		vsnprintf(text, sizeof(text), format, args);
		va_end(args);
	}
	size_t const n = strlen(class);
	if (n > 5 && !strcmp(class + n - 5, "Error")) {
		// Most often something the class library hasn't got
		vmLog(vm, "%s: %s", class, text);
	}
	// The one for running out of memory was made at the start
	if (!strcmp(class, "java/lang/OutOfMemoryError") && s->roots[ROOT_NO_MEMORY]) {
		s->pending = s->roots[ROOT_NO_MEMORY];
		return NATIVE_THROW;
	}
	// (Mostly the same one again, for the few games that go by exceptions)
	if (!vm->threw || strcmp(vm->threw->name, class)) {
		vm->threw = findClass(vm, class);
	}
	const struct Class* const c = vm->threw;
	Ref const thrown = newObject(vm, c ? c : vm->throwable);
	if (!thrown) {
		return NATIVE_THROW;
	}
	if (format) {
		put32(vm, thrown + vm->throwableMessage, newStringUtf(vm, text));
	}
	fillTrace(vm, thrown);
	traceThrown(vm, thrown);
	s->pending = thrown;
	return NATIVE_THROW;
}

bool makeSpares(struct Vm* vm) {
	const struct Class* const c = findClass(vm, "java/lang/OutOfMemoryError");
	return c && (vm->s->roots[ROOT_NO_MEMORY] = newObject(vm, c)) != 0;
}

// Where the thread is, as pairs of a method's number and a place in its code
void fillTrace(struct Vm* vm, Ref thrown) {
	const struct Thread* const t = currentThread(vm);
	const int32_t* const stack = stackOf(vm, vm->s->current);
	int32_t places[TRACE * 2];
	int count = 0;
	bool making = true;   // the exception's own constructors are left out
	for (int32_t f = t->state == THREAD_FREE ? -1 : t->frame; f >= 0 && count < TRACE; f = stack[f + FRAME_PREVIOUS]) {
		const struct Method* const m = vm->methods[stack[f + FRAME_METHOD]];
		making = making && m->owner->throwable && (m->name[0] == '<' || m->owner == vm->throwable);
		if (!making) {
			places[count * 2] = stack[f + FRAME_METHOD];
			places[count++ * 2 + 1] = stack[f + FRAME_PC];
		}
	}
	Ref const trace = newArray(vm, TYPE(T_INT, 1), count * 2);
	if (trace) {
		uint32_t length;
		memcpy(arrayData(vm, trace, &length), places, (size_t) count * 2 * sizeof(*places));
		put32(vm, thrown + vm->throwableTrace, trace);
	}
	vm->s->pending = 0;
}

static int lineOf(const struct Method* m, int32_t pc) {
	int line = -1, from = -1;
	for (int i = 0; i < m->lineCount; i++) {
		const uint8_t* const p = m->lines + i * 4;
		int const start = p[0] << 8 | p[1];
		if (start <= pc && start >= from) {
			from = start;
			line = p[2] << 8 | p[3];
		}
	}
	return line;
}

void describeThrowable(struct Vm* vm, Ref thrown, void (*line)(struct Vm*, const char*)) {
	char text[1024], name[256];
	typeName(vm, typeOf(vm, thrown), name, sizeof(name));
	Ref const message = classOfType(vm, typeOf(vm, thrown))->throwable ? get32(vm, thrown + vm->throwableMessage) : 0;
	int n = snprintf(text, sizeof(text), "%s", name);
	if (message) {
		n += snprintf(text + n, sizeof(text) - (size_t) n, ": ");
		stringText(vm, message, text + n, sizeof(text) - (size_t) n);
	}
	line(vm, text);
	Ref const trace = classOfType(vm, typeOf(vm, thrown))->throwable ? get32(vm, thrown + vm->throwableTrace) : 0;
	uint32_t length = 0;
	const int32_t* const places = trace ? (const int32_t*) (const void*) arrayData(vm, trace, &length) : NULL;
	for (uint32_t i = 0; i + 1 < length && i < TRACE * 2; i += 2) {
		if ((uint32_t) places[i] < vm->methodCount) {
			const struct Method* const m = vm->methods[places[i]];
			typeName(vm, TYPE(m->owner->id, 0), name, sizeof(name));
			int const number = lineOf(m, places[i + 1]);
			if (number >= 0) {
				snprintf(text, sizeof(text), "  at %s.%s, line %d", name, m->name, number);
			} else {
				snprintf(text, sizeof(text), "  at %s.%s, byte %d", name, m->name, places[i + 1]);
			}
			line(vm, text);
		}
	}
}

// --- Strings

Ref newString(struct Vm* vm, const uint16_t* chars, uint32_t length) {
	Ref const value = newArray(vm, TYPE(T_CHAR, 1), (int32_t) length);
	Ref const string = value ? newObject(vm, vm->string) : 0;
	if (string) {
		uint32_t has;
		uint8_t* const to = arrayData(vm, value, &has);
		if (chars && has == length) {
			memcpy(to, chars, length * 2);
		}
		put32(vm, string + vm->stringValue, value);
		put32(vm, string + vm->stringCount, length);
	}
	return string;
}

Ref newStringUtf(struct Vm* vm, const char* text) {
	size_t const size = strlen(text);
	uint16_t small[256];
	uint16_t* const chars = size <= 256 ? small : malloc(size * 2);
	uint32_t n = 0;
	if (!chars) {
		return 0;
	}
	for (const uint8_t* p = (const uint8_t*) text; *p;) {
		if (*p < 0x80 || (p[1] & 0xC0) != 0x80) {
			chars[n++] = *p++;
		} else if (*p < 0xE0) {
			chars[n++] = (uint16_t) ((p[0] & 0x1F) << 6 | (p[1] & 0x3F));
			p += 2;
		} else if ((p[2] & 0xC0) == 0x80) {
			chars[n++] = (uint16_t) ((p[0] & 0xF) << 12 | (p[1] & 0x3F) << 6 | (p[2] & 0x3F));
			p += 3;
		} else {
			chars[n++] = *p++;
		}
	}
	Ref const string = newString(vm, chars, n);
	if (chars != small) {
		free(chars);
	}
	return string;
}

const uint16_t* stringChars(const struct Vm* vm, Ref string, uint32_t* length) {
	uint32_t has;
	const uint8_t* const data = arrayData(vm, get32(vm, string + vm->stringValue), &has);
	uint32_t const offset = get32(vm, string + vm->stringOffset), count = get32(vm, string + vm->stringCount);
	uint32_t const from = offset < has ? offset : has;
	*length = count < has - from ? count : has - from;
	return (const uint16_t*) (const void*) data + from;
}

size_t stringText(const struct Vm* vm, Ref string, char* text, size_t size) {
	uint32_t length;
	const uint16_t* const chars = stringChars(vm, string, &length);
	size_t n = 0;
	for (uint32_t i = 0; i < length && n + 4 < size; i++) {
		unsigned const c = chars[i];
		if (c && c < 0x80) {
			text[n++] = (char) c;
		} else if (c < 0x800) {
			text[n++] = (char) (0xC0 | c >> 6);
			text[n++] = (char) (0x80 | (c & 0x3F));
		} else {
			text[n++] = (char) (0xE0 | c >> 12);
			text[n++] = (char) (0x80 | (c >> 6 & 0x3F));
			text[n++] = (char) (0x80 | (c & 0x3F));
		}
	}
	text[n] = 0;
	return n;
}

Ref literal(struct Vm* vm, uint32_t index) {
	if (!vm->literals[index]) {
		vm->literals[index] = newStringUtf(vm, vm->literalText[index]);
	}
	return vm->literals[index];
}

static uint32_t stringHash(const uint16_t* chars, uint32_t length) {
	uint32_t h = 0;
	for (uint32_t i = 0; i < length; i++) {
		h = h * 31 + chars[i];
	}
	return h;
}

static bool sameString(const struct Vm* vm, Ref a, Ref b) {
	uint32_t m, n;
	const uint16_t* const p = stringChars(vm, a, &m);
	const uint16_t* const q = stringChars(vm, b, &n);
	return m == n && !memcmp(p, q, n * 2);
}

// The strings that aren't constants are in a table of the heap's, found by their hash
Ref internString(struct Vm* vm, Ref string) {
	struct VmState* const s = vm->s;
	uint32_t length;
	const uint16_t* chars = stringChars(vm, string, &length);
	size_t const room = (size_t) length * 3 + 8;
	char* const text = malloc(room);
	if (!text) {
		return 0;
	}
	size_t const size = stringText(vm, string, text, room);
	int32_t const number = literalNumber(vm, text, size);
	free(text);
	if (number >= 0) {
		if (!vm->literals[number]) {
			vm->literals[number] = string;
		}
		return vm->literals[number];
	}
	uint32_t slots = s->interned ? arrayLength(vm, s->interned) : 0;
	if (s->internedCount * 2 >= slots) {
		uint32_t const more = slots ? slots * 2 : 64;
		Ref const table = newArray(vm, TYPE(vm->string->id, 1), (int32_t) more);
		if (!table) {
			return 0;
		}
		for (uint32_t i = 0; i < slots; i++) {
			Ref const old = get32(vm, s->interned + ARRAY_HEADER + i * 4);
			if (old) {
				uint32_t n;
				const uint16_t* const p = stringChars(vm, old, &n);
				uint32_t at = stringHash(p, n) & (more - 1);
				while (get32(vm, table + ARRAY_HEADER + at * 4)) {
					at = (at + 1) & (more - 1);
				}
				put32(vm, table + ARRAY_HEADER + at * 4, old);
			}
		}
		s->interned = table;
		slots = more;
	}
	chars = stringChars(vm, string, &length);
	uint32_t at = stringHash(chars, length) & (slots - 1);
	for (uint32_t n = 0; n < slots; n++, at = (at + 1) & (slots - 1)) {
		Ref const has = get32(vm, s->interned + ARRAY_HEADER + at * 4);
		if (!has) {
			put32(vm, s->interned + ARRAY_HEADER + at * 4, string);
			s->internedCount++;
			return string;
		}
		if (sameString(vm, has, string)) {
			return has;
		}
	}
	return string;
}

// --- Class objects

Ref mirrorOf(struct Vm* vm, uint32_t type) {
	struct VmState* const s = vm->s;
	uint32_t const id = TYPE_ID(type);
	if (!TYPE_DIMS(type) && id < vm->classCount) {
		if (!vm->mirrors[id]) {
			Ref const made = newObject(vm, vm->classClass);
			if (made) {
				put32(vm, made + vm->classType, type);
				vm->mirrors[id] = made;
			}
		}
		return vm->mirrors[id];
	}
	uint32_t room = s->arrayClasses ? arrayLength(vm, s->arrayClasses) : 0;
	for (uint32_t i = 0; i < s->arrayClassCount && i < room; i++) {
		Ref const has = get32(vm, s->arrayClasses + ARRAY_HEADER + i * 4);
		if (get32(vm, has + vm->classType) == type) {
			return has;
		}
	}
	if (s->arrayClassCount >= room) {
		Ref const more = newArray(vm, TYPE(vm->classClass->id, 1), (int32_t) (room * 2 + 8));
		if (!more) {
			return 0;
		}
		for (uint32_t i = 0; i < room; i++) {
			put32(vm, more + ARRAY_HEADER + i * 4, get32(vm, s->arrayClasses + ARRAY_HEADER + i * 4));
		}
		s->arrayClasses = more;
		s->arrayClassCount = room;
	}
	Ref const made = newObject(vm, vm->classClass);
	if (made) {
		put32(vm, made + vm->classType, type);
		put32(vm, s->arrayClasses + ARRAY_HEADER + s->arrayClassCount++ * 4, made);
	}
	return made;
}
