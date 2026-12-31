/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Threads, taking turns by the machine's own clock, and what they wait for.

#include "internal.h"

enum { TURN = 4 };   // a normal thread's turn is this part of a frame's time (a 240th of a second)

int64_t now(const struct Vm* vm) {
	const struct VmState* const s = vm->s;
	int64_t const used = (int64_t) s->used + s->slice - s->left;
	return s->frames * TICKS_PER_FRAME + used * TICKS_PER_FRAME / s->budget;
}

int64_t nowMs(const struct Vm* vm) { return vm->s->startMs + now(vm) / TICKS_PER_MS; }

// --- Frames

bool pushFrame(struct Vm* vm, struct Thread* t, const struct Method* m, Ref lock) {
	int32_t* const stack = stackOf(vm, (int) (t - vm->s->threads));
	int32_t const locals = t->sp - m->argSlots;
	int32_t const frame = locals + m->maxLocals;
	if (frame + FRAME_SLOTS + m->maxStack > STACK_SLOTS) {
		throwNew(vm, "java/lang/StackOverflowError", NULL);
		return false;
	}
	memset(stack + t->sp, 0, (size_t) (frame - t->sp) * sizeof(*stack));
	stack[frame + FRAME_METHOD] = (int32_t) m->id;
	stack[frame + FRAME_PREVIOUS] = t->frame;
	stack[frame + FRAME_PC] = 0;
	stack[frame + FRAME_LOCK] = (int32_t) lock;
	stack[frame + FRAME_CLASS] = 0;
	t->frame = frame;
	t->sp = frame + FRAME_SLOTS;
	return true;
}

int startThread(struct Vm* vm, Ref object, const struct Method* m, int priority) {
	for (int i = 0; i < VM_THREADS; i++) {
		struct Thread* const t = &vm->s->threads[i];
		if (t->state == THREAD_FREE) {
			*t = (struct Thread) { .state = THREAD_READY, .priority = (uint8_t) priority, .object = object, .frame = -1 };
			if (m->argSlots) {
				stackOf(vm, i)[0] = (int32_t) object;
				t->sp = m->argSlots;
			}
			if (!checkMethod(vm, (struct Method*) m) || !pushFrame(vm, t, m, 0)) {
				t->state = THREAD_FREE;
				return -1;
			}
			return i;
		}
	}
	return -1;
}

void endThread(struct Vm* vm, struct Thread* t) {
	if (t->object) {
		put32(vm, t->object + vm->threadSlot, (uint32_t) -1);   // (it can't start again)
		// join() waits on the thread itself
		for (int i = 0; i < VM_THREADS; i++) {
			struct Thread* const w = &vm->s->threads[i];
			if (w->state == THREAD_WAITING && w->on == t->object) {
				wakeThread(vm, w);
			}
		}
	}
	*t = (struct Thread) { .state = THREAD_FREE, .frame = -1 };
}

// --- Locks. An object's second word has the thread that holds its lock, from 1, and how many times.

static int lockOwner(uint32_t word) { return (int) (word & 0xFF) - 1; }

bool ownsLock(const struct Vm* vm, Ref object) { return lockOwner(get32(vm, object + 4)) == vm->s->current; }

static bool takeLock(struct Vm* vm, Ref object, int thread, uint32_t times) {
	uint32_t const word = get32(vm, object + 4);
	if (lockOwner(word) >= 0 && lockOwner(word) != thread) {
		return false;
	}
	put32(vm, object + 4, (((word >> 8) + times) & 0xFFFFFF) << 8 | (uint32_t) (thread + 1));
	return true;
}

bool lockObject(struct Vm* vm, Ref object) { return takeLock(vm, object, vm->s->current, 1); }

// It goes straight to the next one that waits for it, as held no times yet: that one's own try then counts the first. Left
// for whoever comes first, a thread that lets go of it and takes it again in one turn would keep the others out for good, as
// a game that always paints did the thread that brings its keys
static void lockIsFree(struct Vm* vm, Ref object) {
	bool any = false;
	if (vm->noneBlocked) {
		return;
	}
	for (int n = 1; n < VM_THREADS; n++) {
		int const i = (vm->s->current + n) % VM_THREADS;
		struct Thread* const t = &vm->s->threads[i];
		if (t->state == THREAD_BLOCKED && t->on == object) {
			t->state = THREAD_READY;
			put32(vm, object + 4, (uint32_t) (i + 1));
			return;
		}
		any |= t->state == THREAD_BLOCKED;
	}
	vm->noneBlocked = !any;
}

bool unlockObject(struct Vm* vm, Ref object) {
	uint32_t const word = get32(vm, object + 4);
	if (lockOwner(word) != vm->s->current) {
		return false;
	}
	uint32_t const times = (word >> 8) - 1;
	put32(vm, object + 4, times ? times << 8 | (word & 0xFF) : 0);
	if (!times) {
		lockIsFree(vm, object);
	}
	return true;
}

void blockOn(struct Vm* vm, Ref object) {
	struct Thread* const t = currentThread(vm);
	t->state = THREAD_BLOCKED;
	vm->noneBlocked = false;
	t->on = object;
}

enum NativeDone waitOn(struct Vm* vm, Ref object, int64_t ms) {
	struct Thread* const t = currentThread(vm);
	uint32_t const word = get32(vm, object + 4);
	if (lockOwner(word) != vm->s->current) {
		return throwNew(vm, "java/lang/IllegalMonitorStateException", NULL);
	}
	if (t->interrupted) {
		t->interrupted = 0;
		return throwNew(vm, "java/lang/InterruptedException", NULL);
	}
	t->retake = word >> 8;
	t->on = object;
	t->state = THREAD_WAITING;
	t->wakeAt = ms > 0 ? now(vm) + (ms < INT64_MAX / TICKS_PER_MS / 2 ? ms * TICKS_PER_MS : INT64_MAX / 2) : 0;
	put32(vm, object + 4, 0);
	lockIsFree(vm, object);
	return NATIVE_SWITCH;
}

// Ready to run. One that was in wait() takes its lock back first, when its turn comes.
void wakeThread(struct Vm* vm, struct Thread* t) {
	(void) vm;
	t->state = THREAD_READY;
	t->wakeAt = 0;
}

void notifyOn(struct Vm* vm, Ref object, bool all) {
	// The next one after the last to run, so none is always first
	for (int n = 1; n <= VM_THREADS; n++) {
		struct Thread* const t = &vm->s->threads[(vm->s->current + n) % VM_THREADS];
		if (t->state == THREAD_WAITING && t->on == object) {
			wakeThread(vm, t);
			if (!all) {
				return;
			}
		}
	}
}

// --- Turns

// When the first of the threads that wait for a time wakes, 0 for never; the ones whose time it is are woken
static int64_t wakeDue(struct Vm* vm, int64_t at) {
	int64_t first = 0;
	for (int i = 0; i < VM_THREADS; i++) {
		struct Thread* const t = &vm->s->threads[i];
		if (t->state < THREAD_SLEEPING || !t->wakeAt || t->state == THREAD_BLOCKED) {
			continue;
		}
		if (t->wakeAt <= at) {
			wakeThread(vm, t);
		} else if (!first || t->wakeAt < first) {
			first = t->wakeAt;
		}
	}
	return first;
}

static bool nextThread(struct Vm* vm) {
	struct VmState* const s = vm->s;
	for (int n = 1; n <= VM_THREADS; n++) {
		int const i = (s->current + n) % VM_THREADS;
		struct Thread* const t = &s->threads[i];
		if (t->state != THREAD_READY) {
			continue;
		}
		if (t->retake) {
			if (!takeLock(vm, t->on, i, t->retake)) {
				vm->noneBlocked = false;
				t->state = THREAD_BLOCKED;
				continue;
			}
			t->retake = 0;
		}
		t->on = 0;
		s->current = i;
		return true;
	}
	return false;
}

bool vmRunning(const struct Vm* vm) {
	if (vm->s->exited) {
		return false;
	}
	for (int i = 0; i < VM_THREADS; i++) {
		if (vm->s->threads[i].state != THREAD_FREE) {
			return true;
		}
	}
	return false;
}

// A game's loop reads the keys and then clears them. One that came between the two would be lost, and as a loop can be in
// step with the frames, that would be every other one of them
void vmPatience(struct Vm* vm) {
	vm->s->patience = vm->s->budget;
}

void vmFrame(struct Vm* vm, int32_t budget) {
	struct VmState* const s = vm->s;
	// Work past the last frame's end comes off this one's, in this one's units
	s->used = (int32_t) ((int64_t) s->used * budget / s->budget);
	s->budget = budget;
	int64_t const start = s->frames * TICKS_PER_FRAME;
	while (s->used < budget && !s->exited) {
		s->slice = s->left = 0;
		int64_t const first = wakeDue(vm, now(vm));
		// The time the next one wakes, as work to be done by then, rounded up. (Not for one that sleeps past this frame: some
		// do for as long as there is, and that's too much to multiply)
		int64_t due = first && first - start < TICKS_PER_FRAME ? ((first - start) * budget + TICKS_PER_FRAME - 1) / TICKS_PER_FRAME : budget;
		due = due < budget ? due : budget;
		bool const goesOn = s->patience > 0 && s->cut && s->threads[s->current].state == THREAD_READY && !s->threads[s->current].retake;
		if (!goesOn) {
			s->patience = 0;
		}
		if (!goesOn && !nextThread(vm)) {
			s->used = due > s->used ? (int32_t) due : s->used + 1;
			continue;
		}
		int32_t turn = (int32_t) ((int64_t) budget * s->threads[s->current].priority / (5 * TURN));
		turn = turn < 1 ? 1 : turn;
		int32_t const room = due > s->used ? (int32_t) due - s->used : 1;
		s->slice = s->left = turn < room ? turn : room;
		s->cut = 1;
		interpret(vm);
		s->cut = s->cut && s->threads[s->current].state == THREAD_READY;   // (sleeping or waiting is giving it up too)
		s->patience -= goesOn ? s->slice - s->left : 0;
		s->used += s->slice - s->left > 0 ? s->slice - s->left : 1;
		s->slice = s->left = 0;
	}
	s->used = s->exited ? 0 : s->used - budget;
	s->frames++;
}
