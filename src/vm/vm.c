/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Starting and stopping the machine, and its save states.

#include "internal.h"

#include "crc32.h"

#include <stdio.h>
#include <stdlib.h>

enum { STATE_MAGIC = 0x324A5141 };   // and the layout's version, in the low digit: "AQJ2"

static size_t aligned(size_t at) { return (at + 63) & ~(size_t) 63; }

// Where the parts of the block are
static size_t lay(struct Vm* vm, uint8_t* block, uint32_t heapSize) {
	size_t at = aligned(sizeof(struct VmState));
	#define PART(pointer, bytes) do { if (block) { vm->pointer = (void*) (block + at); } at = aligned(at + (bytes)); } while (0)
	PART(statics, vm->staticCount * sizeof(int32_t));
	PART(literals, vm->literalCount * sizeof(Ref));
	PART(mirrors, vm->classCount * sizeof(Ref));
	PART(classStates, vm->classCount);
	PART(classOwners, vm->classCount);
	PART(device, vm->deviceSize);
	PART(starts, heapSize / 64);
	PART(stacks, (size_t) VM_THREADS * STACK_SLOTS * sizeof(int32_t));
	PART(heap, heapSize + HEAP_GUARD);
	#undef PART
	return at;
}

static bool startMain(struct Vm* vm, const struct VmConfig* config) {
	const struct Class* const c = findClass(vm, config->main);
	// (A class that couldn't be linked has no methods that can run)
	const struct Method* const m = c && !c->broken ? findMethodText(vm, c, "main", "([Ljava/lang/String;)V") : NULL;
	Ref const arguments = m ? newArray(vm, TYPE(vm->string->id, 1), config->argument ? 1 : 0) : 0;
	if (arguments && config->argument) {
		put32(vm, arguments + ARRAY_HEADER, newStringUtf(vm, config->argument));
	}
	if (!arguments || !(m->flags & ACC_STATIC) || startThread(vm, arguments, m, 5) < 0) {
		snprintf(vm->error, sizeof(vm->error), "there's no %s.main to start", config->main);
		return false;
	}
	vm->s->threads[0].object = 0;   // (Thread.currentThread makes it one)
	return true;
}

// Whether the game's own classes name one of these, or for one that ends with a /, any in that package
static bool namesAny(const struct Vm* vm, const char* const* names) {
	for (uint32_t i = FIRST_CLASS; names && i < vm->classCount; i++) {
		const struct Class* const c = vm->classes[i];
		for (uint32_t k = 1; !c->library && k < c->constantCount; k++) {
			uint32_t const text = c->constants[k].tag == 7 ? c->constants[k].a : 0;
			const char* const name = text && text < c->constantCount && c->constants[text].tag == 1 ? c->constants[text].v.s : NULL;
			for (const char* const* n = names; name && *n; n++) {
				size_t const length = strlen(*n);
				if (!strncmp(*n, name, length) && ((*n)[length - 1] == '/' || !name[length])) {
					return true;
				}
			}
		}
	}
	return false;
}

struct Vm* vmOpen(const struct VmConfig* config, char* error, size_t errorSize) {
	struct Vm* const vm = calloc(1, sizeof(*vm));
	if (!vm) {
		snprintf(error, errorSize, "out of memory");
		return NULL;
	}
	vm->user = config->user;
	vm->printUser = config->printUser;
	vm->deviceSize = config->deviceSize;
	vm->print = config->print;
	vm->log = config->log;
	vm->natives[0] = langNatives;
	vm->natives[1] = ioNatives;
	for (int i = 0; config->natives && config->natives[i] && i < (int) (sizeof(vm->natives) / sizeof(*vm->natives)) - 2; i++) {
		vm->natives[2 + i] = config->natives[i];
	}
	snprintf(vm->error, sizeof(vm->error), "out of memory");
	uint32_t const heapSize = config->heapSize;
	bool good = heapSize >= 1 << 16 && !(heapSize & (heapSize - 1)) && loadProgram(vm, config);
	if (good) {
		vm->asked = namesAny(vm, config->askedFor);
		vm->rivals = namesAny(vm, config->ofMaker) ? config->rivals : NULL;
		vm->deviceSize += namesAny(vm, config->moreFor) ? config->moreSize : 0;
		vm->blockSize = lay(vm, NULL, heapSize);
		vm->s = calloc(1, vm->blockSize);
		vm->mark = calloc(1, heapSize / 64);
		vm->markStack = malloc(heapSize / 8 * sizeof(*vm->markStack));
		good = vm->s && vm->mark && vm->markStack;
	}
	if (good) {
		struct VmState* const s = vm->s;
		lay(vm, (uint8_t*) s, heapSize);
		vm->mask = heapSize - 1;
		s->magic = STATE_MAGIC;
		s->size = (uint32_t) vm->blockSize;
		s->heapSize = heapSize;
		s->program[0] = arqCrc32(libraryJar, librarySize);
		s->program[1] = config->jar ? arqCrc32(config->jar, config->jarSize) ^ vm->ownMaker : 0;   // (other classes, another program)
		s->startMs = config->startMs;
		s->budget = 1;
		for (int i = 0; i < VM_THREADS; i++) {
			s->threads[i].frame = -1;
		}
		heapReset(vm);
		good = makeSpares(vm) && (!config->main || startMain(vm, config));
	}
	if (!good) {
		snprintf(error, errorSize, "%s", vm->error);
		vmClose(vm);
		return NULL;
	}
	return vm;
}

void vmClose(struct Vm* vm) {
	if (vm) {
		freeProgram(vm);
		free(vm->s);
		free(vm->mark);
		free(vm->markStack);
		free(vm);
	}
}

// --- Save states: the block, the stacks and the heap's two ends only as far as they're used, and zeros for the rest

size_t vmStateSize(const struct Vm* vm) { return vm->blockSize; }

static uint32_t lowPart(const struct VmState* s) {
	uint32_t const top = ((s->heapTop + 16) & ~511u) + 512;
	return top < s->heapSize ? top : s->heapSize;
}

static uint32_t highPart(const struct VmState* s) {   // where it starts
	uint32_t const from = s->heapLow & ~511u;
	return from > lowPart(s) ? from : lowPart(s);
}

void vmSave(const struct Vm* vm, void* data) {
	const struct VmState* const s = vm->s;
	const uint8_t* const from = (const uint8_t*) s;
	uint8_t* const to = data;
	size_t at = (size_t) ((const uint8_t*) vm->starts - from);
	memcpy(to, from, at);
	#define PART(offset, used) do { \
		size_t const start = (offset), bytes = (used); \
		memset(to + at, 0, start - at); \
		memcpy(to + start, from + start, bytes); \
		at = start + bytes; \
	} while (0)
	uint32_t const low = lowPart(s), high = highPart(s);
	PART(at, low / 64);
	PART((size_t) (vm->starts - from) + high / 64, (s->heapSize - high) / 64);
	for (int i = 0; i < VM_THREADS; i++) {
		if (s->threads[i].state != THREAD_FREE) {
			PART((size_t) ((const uint8_t*) stackOf(vm, i) - from), (size_t) s->threads[i].sp * sizeof(int32_t));
		}
	}
	PART((size_t) (vm->heap - from), low);
	PART((size_t) (vm->heap - from) + high, s->heapSize - high);
	#undef PART
	memset(to + at, 0, vm->blockSize - at);
}

// Whether a thread's frames are ones the machine could have made: every place in the code is an instruction's,
// and the stack as deep as it is there
static bool goodThread(struct Vm* vm, const struct Thread* t, const int32_t* stack) {
	if (t->state > THREAD_PARKED || t->priority < 1 || t->priority > 10 || t->sp < FRAME_SLOTS || t->sp > STACK_SLOTS) {
		return false;
	}
	int32_t frame = t->frame, sp = t->sp;
	for (;;) {
		if (frame < 0 || frame > sp - FRAME_SLOTS) {
			return false;
		}
		uint32_t const id = (uint32_t) stack[frame + FRAME_METHOD], pc = (uint32_t) stack[frame + FRAME_PC];
		if (id >= vm->methodCount || (uint32_t) stack[frame + FRAME_CLASS] >= vm->classCount) {
			return false;
		}
		struct Method* const m = vm->methods[id];
		if (!checkMethod(vm, m) || pc >= m->codeLength || m->depths[pc] == NO_DEPTH || frame < m->maxLocals ||
			sp != frame + FRAME_SLOTS + m->depths[pc] || frame + FRAME_SLOTS + m->maxStack > STACK_SLOTS) {
			return false;
		}
		int32_t const previous = stack[frame + FRAME_PREVIOUS];
		if (previous < 0) {
			return frame == m->maxLocals;
		}
		// What it returns is where its arguments were
		int const returns = m->returns == 'V' ? 0 : m->returns == 'J' || m->returns == 'D' ? 2 : 1;
		sp = frame - m->maxLocals + returns;
		if (previous >= frame) {
			return false;
		}
		frame = previous;
	}
}

bool vmLoad(struct Vm* vm, const void* data, size_t size) {
	const uint8_t* const from = data;
	uint8_t* const to = (uint8_t*) vm->s;
	struct VmState s;
	if (size < vm->blockSize) {
		return false;
	}
	memcpy(&s, from, sizeof(s));
	if (s.magic != STATE_MAGIC || s.size != vm->s->size || memcmp(s.program, vm->s->program, sizeof(s.program)) ||
		s.heapSize != vm->s->heapSize || s.budget <= 0 || s.used < 0 || s.frames < 0 || s.frames > INT64_MAX / TICKS_PER_FRAME / 4 ||
		s.current < 0 || s.current >= VM_THREADS || s.at > s.end || s.end > s.heapSize || (s.at & 7) || (s.end & 7) ||
		s.heapTop > s.heapSize || s.heapLow > s.heapSize) {
		return false;
	}
	vm->noneBlocked = false;
	size_t const stacks = (size_t) ((uint8_t*) vm->stacks - to);
	for (int i = 0; i < VM_THREADS; i++) {
		if (s.threads[i].state != THREAD_FREE &&
			!goodThread(vm, &s.threads[i], (const int32_t*) (const void*) (from + stacks) + (size_t) i * STACK_SLOTS)) {
			return false;
		}
	}
	// Instructions rewritten since a class was ready don't look whether it is: if one isn't in this state,
	// they're put back as they were
	const uint8_t* const states = from + (vm->classStates - to);
	bool earlier = false;
	for (uint32_t i = 0; i < vm->classCount; i++) {
		if (states[i] > CLASS_FAILED) {
			return false;
		}
		earlier |= vm->classStates[i] == CLASS_READY && states[i] != CLASS_READY;
	}
	for (uint32_t i = 0; earlier && i < vm->methodCount; i++) {
		struct Method* const m = vm->methods[i];
		if (m->code && !m->bad) {
			memcpy(m->code, m->original, m->codeLength);
		}
	}
	size_t const starts = (size_t) (vm->starts - to), heap = (size_t) (vm->heap - to);
	memcpy(to, from, starts);
	memcpy(vm->starts, from + starts, s.heapSize / 64);
	for (int i = 0; i < VM_THREADS; i++) {
		if (s.threads[i].state != THREAD_FREE) {
			memcpy(stackOf(vm, i), from + stacks + (size_t) i * STACK_SLOTS * sizeof(int32_t), (size_t) s.threads[i].sp * sizeof(int32_t));
		}
	}
	uint32_t const high = highPart(&s);
	memcpy(vm->heap, from + heap, lowPart(&s));
	memcpy(vm->heap + high, from + heap + high, s.heapSize - high);
	return true;
}
