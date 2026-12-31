/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Objects: made one after another in a hole of the heap until it's full, then in the next. When no hole is
// large enough, the ones nothing reaches are cleared away, and the space between the rest is the new holes.
// Objects never move. The threads' stacks don't say which of their values are references, so any that could
// be one is taken for it.
//
// It doesn't wait for the heap to be full, as by then the few that stay are spread over all of it, with no large hole left.
//
// Small objects fill the holes from the lowest up and large ones from the highest down, so the small ones that
// live long don't end up between the large ones and break up the room for the next.

#include "internal.h"

enum { SMALLEST_HOLE = 32, USUAL_HOLE = 512, LARGE = 1024 };

static uint32_t rounded(uint32_t size) { return (size + 7) & ~7u; }

static uint32_t objectSize(const struct Vm* vm, Ref at) {
	uint32_t const type = typeOf(vm, at);
	if (type >> 16 || TYPE_ID(type) < FIRST_CLASS) {
		uint64_t const size = ARRAY_HEADER + (uint64_t) arrayLength(vm, at) * (unsigned) elementSize(type);
		return size > vm->s->heapSize ? vm->s->heapSize : rounded((uint32_t) size);
	}
	return rounded(vm->classes[TYPE_ID(type) & vm->classMask]->size);
}

static bool isObject(const struct Vm* vm, uint32_t v) {
	return !(v & 7) && v < vm->s->heapSize && vm->starts[v >> 6] >> (v >> 3 & 7) & 1;
}

uint8_t* arrayData(const struct Vm* vm, Ref array, uint32_t* length) {
	uint32_t const at = (array + ARRAY_HEADER) & vm->mask;
	uint32_t const room = (vm->s->heapSize - at) / (unsigned) elementSize(typeOf(vm, array));
	uint32_t const has = arrayLength(vm, array);
	*length = has < room ? has : room;
	return vm->heap + at;
}

static void collectNext(struct VmState* s) {   // when there's twice as much, or an eighth of the heap more
	s->collectAt = s->inUse + (s->inUse > s->heapSize / 8 ? s->inUse : s->heapSize / 8);
}

void heapReset(struct Vm* vm) {
	struct VmState* const s = vm->s;
	s->at = s->heapTop = 8;
	s->end = s->heapLow = s->heapSize;
	s->holes = s->smallHoles = 0;
	s->inUse = 0;
	collectNext(s);
}

// (Whatever a game has written over a hole, it's only followed when it's one)
static bool isHole(const struct Vm* vm, uint32_t at) {
	uint32_t const size = get32(vm, at + 4);
	return at && !(at & 7) && at < vm->s->heapSize && typeOf(vm, at) == TYPE_FREE && !(size & 7) && size <= vm->s->heapSize - at;
}

// Takes a hole with room for size out of the list, and gives where it is; 0 for none
static uint32_t takeHole(struct Vm* vm, uint32_t size, uint32_t* holeSize) {
	struct VmState* const s = vm->s;
	uint32_t before = 0, at = s->holes;
	for (uint32_t n = s->heapSize / SMALLEST_HOLE; isHole(vm, at) && n; n--) {
		uint32_t const has = get32(vm, at + 4), next = get32(vm, at + 8);
		if (has >= size) {
			if (before) {
				put32(vm, before + 8, next);
			} else {
				s->holes = next;
			}
			*holeSize = has;
			return at;
		}
		before = at;
		at = next;
	}
	return 0;
}

// The next small one. Those that turn out too small are left for the next collection to find, not looked at time and again:
// there can be a hundred thousand
static uint32_t takeSmallHole(struct Vm* vm, uint32_t size, uint32_t* holeSize) {
	uint32_t* const first = &vm->s->smallHoles;
	for (uint32_t n = vm->s->heapSize / SMALLEST_HOLE; isHole(vm, *first) && n; n--) {
		uint32_t const at = *first;
		*holeSize = get32(vm, at + 4);
		*first = get32(vm, at + 8);
		if (*holeSize >= size) {
			return at;
		}
	}
	return *first = 0;
}

static void giveHole(struct Vm* vm, uint32_t at, uint32_t size) {
	if (size >= SMALLEST_HOLE) {
		uint32_t* const first = size < USUAL_HOLE ? &vm->s->smallHoles : &vm->s->holes;
		put32(vm, at, TYPE_FREE);
		put32(vm, at + 4, size);
		put32(vm, at + 8, *first);
		*first = at;
	}
}

// For small ones: the hole they're made in, filled, gives way to the lowest there is
static Ref allocateLow(struct Vm* vm, uint32_t size) {
	struct VmState* const s = vm->s;
	if (s->end - s->at < size) {
		uint32_t has = 0;
		uint32_t hole = takeHole(vm, size, &has);
		hole = hole ? hole : takeSmallHole(vm, size, &has);
		if (!hole) {
			return 0;
		}
		s->at = hole;
		s->end = hole + has;
	}
	Ref const at = s->at;
	s->at += size;
	s->heapTop = s->at > s->heapTop ? s->at : s->heapTop;
	return at;
}

// For large ones: the end of the highest hole with room
static Ref allocateHigh(struct Vm* vm, uint32_t size) {
	struct VmState* const s = vm->s;
	uint32_t best = s->end - s->at >= size ? s->at : 0;
	bool listed = false;
	for (uint32_t at = s->holes, n = s->heapSize / SMALLEST_HOLE; isHole(vm, at) && n; at = get32(vm, at + 8), n--) {
		if (get32(vm, at + 4) >= size && at > best) {
			best = at;
			listed = true;
		}
	}
	if (!best) {
		return 0;
	}
	Ref at;
	if (listed) {
		uint32_t const left = get32(vm, best + 4) - size;
		at = best + left;
		if (left >= SMALLEST_HOLE) {
			put32(vm, best + 4, left);
		} else {
			uint32_t has;
			at = takeHole(vm, left + size, &has);   // (the first as large: this one, or as good)
			giveHole(vm, at + size, has - size);
		}
	} else {
		at = s->end -= size;
	}
	s->heapLow = at < s->heapLow ? at : s->heapLow;
	return at;
}

static Ref allocate(struct Vm* vm, uint32_t size) {
	Ref (*const from)(struct Vm*, uint32_t) = size >= LARGE ? allocateHigh : allocateLow;
	Ref at = vm->s->inUse < vm->s->collectAt ? from(vm, size) : 0;
	if (!at) {
		collect(vm);
		at = from(vm, size);
	}
	if (at) {
		memset(vm->heap + at, 0, size);
		vm->s->inUse += size;
	}
	return at;
}

static Ref finish(struct Vm* vm, Ref at, uint32_t type, uint32_t size) {
	put32(vm, at, type);
	vm->starts[at >> 6] |= (uint8_t) (1u << (at >> 3 & 7));
	vm->s->recent[vm->s->recentAt++ % RECENT] = at;
	vm->s->left -= (int32_t) (size >> 4) + 8;
	return at;
}

static void full(struct Vm* vm, uint64_t size) {
	uint32_t largest = vm->s->end - vm->s->at, count = 0;
	for (uint32_t at = vm->s->holes; at && at < vm->s->heapSize && count < 1000000; at = get32(vm, at + 8), count++) {
		largest = get32(vm, at + 4) > largest ? get32(vm, at + 4) : largest;
	}
	throwNew(vm, "java/lang/OutOfMemoryError", "%llu bytes, with %u in use and the largest of %u holes %u", (unsigned long long) size,
		vm->s->inUse, count + 1, largest);
}

Ref newObject(struct Vm* vm, const struct Class* c) {
	uint32_t const size = rounded(c->size);
	Ref const at = allocate(vm, size);
	if (!at) {
		full(vm, size);
		return 0;
	}
	return finish(vm, at, TYPE(c->id, 0), size);
}

Ref newArray(struct Vm* vm, uint32_t type, int32_t length) {
	uint64_t const bytes = ARRAY_HEADER + (uint64_t) (uint32_t) length * (unsigned) elementSize(type);
	Ref const at = length < 0 || bytes > vm->s->heapSize ? 0 : allocate(vm, rounded((uint32_t) bytes));
	if (!at) {
		full(vm, bytes);
		return 0;
	}
	put32(vm, at + 8, (uint32_t) length);
	return finish(vm, at, type, rounded((uint32_t) bytes));
}

uint32_t freeMemory(const struct Vm* vm) { return vm->s->heapSize - 8 - vm->s->inUse; }

static void mark(struct Vm* vm, uint32_t v) {
	if (v && isObject(vm, v) && !(vm->mark[v >> 6] >> (v >> 3 & 7) & 1)) {
		vm->mark[v >> 6] |= (uint8_t) (1u << (v >> 3 & 7));
		vm->markStack[vm->markCount++] = v;   // (there's room for every object there can be)
	}
}

static void markAll(struct Vm* vm, const uint32_t* values, size_t count) {
	for (size_t i = 0; i < count; i++) {
		mark(vm, values[i]);
	}
}

static void markReached(struct Vm* vm) {
	while (vm->markCount) {
		Ref const at = vm->markStack[--vm->markCount];
		uint32_t const type = typeOf(vm, at);
		if (type >> 16) {
			if (TYPE_DIMS(type) > 1 || TYPE_ID(type) >= FIRST_CLASS) {
				uint32_t length;
				const uint8_t* const data = arrayData(vm, at, &length);
				markAll(vm, (const uint32_t*) (const void*) data, length);
			}
			continue;
		}
		const struct Class* const c = vm->classes[TYPE_ID(type) & vm->classMask];
		for (uint32_t i = 0; i < c->refCount; i++) {
			if (!c->weak || c->refs[i] != vm->weakReferent) {
				mark(vm, get32(vm, at + c->refs[i]));
			}
		}
	}
}

void collect(struct Vm* vm) {
	struct VmState* const s = vm->s;
	size_t const bytes = s->heapSize / 64;
	// (Nothing's between these two, so there's nothing to look at)
	size_t below = ((size_t) s->heapTop / 64 + 8) & ~(size_t) 7, above = (size_t) s->heapLow / 64 & ~(size_t) 7;
	if (below >= above) {
		below = above = 0;
	}
	memset(vm->mark, 0, below);
	memset(vm->mark + above, 0, bytes - above);
	vm->markCount = 0;
	markAll(vm, s->recent, s->recentAt < RECENT ? s->recentAt : RECENT);
	markAll(vm, s->roots, VM_ROOTS);
	mark(vm, s->pending);
	mark(vm, s->interned);
	mark(vm, s->arrayClasses);
	markAll(vm, vm->literals, vm->literalCount);
	markAll(vm, vm->mirrors, vm->classCount);
	for (uint32_t i = 0; i < vm->staticRefCount; i++) {
		mark(vm, (uint32_t) vm->statics[vm->staticRefs[i]->at]);
	}
	for (int i = 0; i < VM_THREADS; i++) {
		const struct Thread* const t = &s->threads[i];
		if (t->state != THREAD_FREE) {
			mark(vm, t->object);
			mark(vm, t->on);
			mark(vm, t->thrown);
			markAll(vm, (const uint32_t*) stackOf(vm, i), (size_t) t->sp);
		}
	}
	markReached(vm);
	// The space between the objects reached is the new holes, the lowest first
	uint32_t gap = 8, inUse = 0, last[2] = { 0, 0 };
	uint32_t* const first[2] = { &s->holes, &s->smallHoles };
	s->holes = s->smallHoles = 0;
	for (size_t i = 0; i <= bytes; i += 8) {   // (eight bytes of marks at a time; the heap's size is a power of two)
		uint64_t bits = 1;
		i = i == below ? above : i;
		if (i < bytes) {
			memcpy(&bits, vm->mark + i, sizeof(bits));
		}
		for (; bits; bits &= bits - 1) {
			uint32_t const at = i < bytes ? (uint32_t) i * 64 + (uint32_t) __builtin_ctzll(bits) * 8 : s->heapSize;
			uint32_t const size = at > gap ? at - gap : 0;
			if (size >= SMALLEST_HOLE) {
				int const small = size < USUAL_HOLE;
				put32(vm, gap, TYPE_FREE);
				put32(vm, gap + 4, size);
				put32(vm, gap + 8, 0);
				if (last[small]) {
					put32(vm, last[small] + 8, gap);
				} else {
					*first[small] = gap;
				}
				last[small] = gap;
			}
			if (i < bytes) {
				uint32_t const has = objectSize(vm, at);
				inUse += has;
				gap = at + has > gap ? at + has : gap;
				// References that don't keep their object
				uint32_t const type = typeOf(vm, at);
				if (!(type >> 16) && vm->classes[TYPE_ID(type) & vm->classMask]->weak) {
					Ref const to = get32(vm, at + vm->weakReferent);
					if (!isObject(vm, to) || !(vm->mark[to >> 6] >> (to >> 3 & 7) & 1)) {
						put32(vm, at + vm->weakReferent, 0);
					}
				}
			}
		}
	}
	memcpy(vm->starts, vm->mark, below);
	memcpy(vm->starts + above, vm->mark + above, bytes - above);
	s->at = s->end = 0;
	s->inUse = inUse;
	collectNext(s);
	s->collections++;
	s->left -= (int32_t) (inUse >> 6);
}

// Some games ask for it with every frame. There's nothing to win when little has been made since the last time
void collectAsked(struct Vm* vm) {
	struct VmState* const s = vm->s;
	uint32_t const eighth = s->heapSize / 8, then = s->collectAt > 2 * eighth ? s->collectAt / 2 : s->collectAt - eighth;   // (as collectNext has it)
	if (!s->collections || s->inUse - then >= s->heapSize / 128) {
		collect(vm);
	} else {
		s->left -= (int32_t) (s->inUse >> 6);   // (the phone's time it takes, as it'd be otherwise)
	}
}
