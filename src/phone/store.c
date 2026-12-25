/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The record stores, in the memory that's the game's save file:
//
//   "ARMS", the bytes in use after these eight
//   each store: its size with this, version, next record's number, records, modified (8), name's length, the name (UTF-8), to 4
//   each of its records: number, length, the bytes, to 4
//
// All in the low byte first. A file from elsewhere is checked when it's loaded, and nothing it says is trusted after.

#include "phone/phone.h"
#include "vm/internal.h"

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

enum { HEAD = 8, STORE_HEAD = 28, RECORD_HEAD = 8, S_SIZE = 0, S_VERSION = 4, S_NEXT = 8, S_COUNT = 12, S_TIME = 16, S_NAME = 24, NAME_ROOM = 128 };

static uint32_t get(const uint8_t* p) { return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }
static void put(uint8_t* p, uint32_t v) { p[0] = (uint8_t) v, p[1] = (uint8_t) (v >> 8), p[2] = (uint8_t) (v >> 16), p[3] = (uint8_t) (v >> 24); }
static uint32_t four(uint32_t v) { return (v + 3) & ~3u; }

static uint32_t used(const uint8_t* m) {
	uint32_t const v = get(m + 4);
	return v <= STORE_SIZE - HEAD ? v : 0;
}

// Whether the store at p, with room bytes from there on, is whole
static bool goodStore(const uint8_t* p, uint32_t room) {
	if (room < STORE_HEAD) {
		return false;
	}
	uint32_t const size = get(p + S_SIZE), name = get(p + S_NAME);
	if (size > room || (size & 3) || name >= NAME_ROOM || size < STORE_HEAD + four(name)) {
		return false;
	}
	uint32_t at = STORE_HEAD + four(name), count = 0;
	for (; at < size; count++) {
		if (size - at < RECORD_HEAD || get(p + at + 4) > size - at - RECORD_HEAD) {
			return false;
		}
		at += RECORD_HEAD + four(get(p + at + 4));
	}
	return at == size && count == get(p + S_COUNT);
}

void storeCheck(uint8_t* m) {
	uint32_t const all = used(m);
	uint32_t at = 0;
	bool good = !memcmp(m, "ARMS", 4) && all == get(m + 4);
	while (good && at < all) {
		good = goodStore(m + HEAD + at, all - at);
		at += good ? get(m + HEAD + at) : 0;
	}
	if (!good) {
		memset(m, 0, STORE_SIZE);
		memcpy(m, "ARMS", 4);
	}
}

// (A save state's memory is a game's to have damaged too, so the walk stops at anything wrong)
static uint8_t* findStore(uint8_t* m, const char* name) {
	uint32_t const all = used(m), length = (uint32_t) strlen(name);
	for (uint32_t at = 0; at < all;) {
		uint8_t* const p = m + HEAD + at;
		if (!goodStore(p, all - at)) {
			return NULL;
		}
		if (get(p + S_NAME) == length && !memcmp(p + STORE_HEAD, name, length)) {
			return p;
		}
		at += get(p);
	}
	return NULL;
}

static uint8_t* firstRecord(uint8_t* p) { return p + STORE_HEAD + four(get(p + S_NAME)); }

static uint8_t* findRecord(uint8_t* p, uint32_t id) {
	uint8_t* const end = p ? p + get(p) : NULL;
	for (uint8_t* r = p ? firstRecord(p) : NULL; r < end; r += RECORD_HEAD + four(get(r + 4))) {
		if (get(r) == id) {
			return r;
		}
	}
	return NULL;
}

// Makes the bytes from at on into size ones, moving what's behind them; false when it doesn't fit
static bool resize(uint8_t* m, uint8_t* at, uint32_t was, uint32_t size) {
	uint32_t const all = used(m);
	uint8_t* const end = m + HEAD + all;
	if (size > was && size - was > STORE_SIZE - HEAD - all) {
		return false;
	}
	memmove(at + size, at + was, (size_t) (end - at - was));
	if (size < was) {
		memset(end - (was - size), 0, was - size);
	}
	put(m + 4, all + size - was);
	return true;
}

static uint8_t* memory(struct Vm* vm) { return phoneOf(vm)->state->store; }

static void changed(struct Vm* vm, uint8_t* p) {
	int64_t const at = nowMs(vm);
	put(p + S_VERSION, get(p + S_VERSION) + 1);
	put(p + S_TIME, (uint32_t) at);
	put(p + S_TIME + 4, (uint32_t) ((uint64_t) at >> 32));
	phoneOf(vm)->state->storeChanges++;
}

#define STORE(p) char name[NAME_ROOM]; NOT_NULL(args[0]); stringText(vm, REF(0), name, sizeof(name)); uint8_t* const p = findStore(memory(vm), name)

// Whether it's there, made if it isn't and make says so: 1 there, 0 not, -1 no room
NATIVE(storeOpen) {
	STORE(p);
	uint8_t* const m = memory(vm);
	if (p || !args[1]) {
		args[0] = p != NULL;
		return NATIVE_OK;
	}
	uint32_t const length = (uint32_t) strlen(name), size = STORE_HEAD + four(length);
	uint8_t* const at = m + HEAD + used(m);
	args[0] = -1;
	if (resize(m, at, 0, size)) {
		memset(at, 0, size);
		put(at + S_SIZE, size);
		put(at + S_NEXT, 1);
		put(at + S_NAME, length);
		memcpy(at + STORE_HEAD, name, length);
		changed(vm, at);
		put(at + S_VERSION, 0);
		args[0] = 1;
	}
	return NATIVE_OK;
}

NATIVE(storeDelete) {
	STORE(p);
	args[0] = p != NULL;
	if (p) {
		resize(memory(vm), p, get(p), 0);
		phoneOf(vm)->state->storeChanges++;
	}
	return NATIVE_OK;
}

NATIVE(storeName) {   // the nth store's, null past the last
	uint8_t* const m = memory(vm);
	uint32_t const all = used(m);
	int32_t n = args[0];
	args[0] = 0;
	for (uint32_t at = 0; at < all && goodStore(m + HEAD + at, all - at); at += get(m + HEAD + at)) {
		if (!n--) {
			char name[NAME_ROOM] = { 0 };
			memcpy(name, m + HEAD + at + STORE_HEAD, get(m + HEAD + at + S_NAME));
			args[0] = (int32_t) newStringUtf(vm, name);
			return args[0] ? NATIVE_OK : NATIVE_THROW;
		}
	}
	return NATIVE_OK;
}

NATIVE(storeAbout) {   // 0 its size, 1 version, 2 next record's number, 3 records, 4 bytes free
	STORE(p);
	static const uint8_t where[4] = { S_SIZE, S_VERSION, S_NEXT, S_COUNT };
	args[0] = args[1] == 4 ? STORE_SIZE - HEAD - (int32_t) used(memory(vm)) : p ? (int32_t) get(p + where[args[1] & 3]) : 0;
	return NATIVE_OK;
}

NATIVE(storeTime) {
	STORE(p);
	setSlot64(args, p ? (int64_t) ((uint64_t) get(p + S_TIME + 4) << 32 | get(p + S_TIME)) : 0);
	return NATIVE_OK;
}

// (name, id, bytes, from, count): a new record for id 0. Its number, 0 when there's no such record, -1 for no room
NATIVE(storeWrite) {
	STORE(p);
	uint32_t length = 0;
	const uint8_t* const data = args[2] ? arrayData(vm, REF(2), &length) : NULL;
	uint32_t const from = (uint32_t) args[3], count = data ? (uint32_t) args[4] : 0;
	uint32_t id = (uint32_t) args[1];
	args[0] = 0;
	if (!p || from > length || count > length - from) {
		return NATIVE_OK;
	}
	uint8_t* r = id ? findRecord(p, id) : p + get(p);
	if (!r) {
		return NATIVE_OK;
	}
	uint32_t const was = id ? RECORD_HEAD + four(get(r + 4)) : 0, size = count <= STORE_SIZE ? RECORD_HEAD + four(count) : STORE_SIZE;
	args[0] = -1;
	if (!resize(memory(vm), r, was, size)) {
		return NATIVE_OK;
	}
	put(p + S_SIZE, get(p) + size - was);
	if (!id) {
		id = get(p + S_NEXT);
		put(p + S_NEXT, id + 1);
		put(p + S_COUNT, get(p + S_COUNT) + 1);
	}
	memset(r + size - 4, 0, 4);
	put(r, id);
	put(r + 4, count);
	if (count) {
		memcpy(r + RECORD_HEAD, data + from, count);
	}
	changed(vm, p);
	vm->s->left -= (int32_t) (count >> 2) + 200;
	args[0] = (int32_t) id;
	return NATIVE_OK;
}

NATIVE(storeSize) {   // a record's, -1 for no such one
	STORE(p);
	const uint8_t* const r = findRecord(p, (uint32_t) args[1]);
	args[0] = r ? (int32_t) get(r + 4) : -1;
	return NATIVE_OK;
}

NATIVE(storeRead) {   // (name, id, bytes, at)
	STORE(p);
	NOT_NULL(args[2]);
	const uint8_t* const r = findRecord(p, (uint32_t) args[1]);
	uint32_t length = 0;
	uint8_t* const into = arrayData(vm, REF(2), &length);
	uint32_t const at = (uint32_t) args[3];
	if (r && at <= length && get(r + 4) <= length - at) {
		memcpy(into + at, r + RECORD_HEAD, get(r + 4));
		vm->s->left -= (int32_t) (get(r + 4) >> 2) + 100;
	}
	return NATIVE_OK;
}

NATIVE(storeRemove) {
	STORE(p);
	uint8_t* const r = findRecord(p, (uint32_t) args[1]);
	args[0] = r != NULL;
	if (r) {
		uint32_t const was = RECORD_HEAD + four(get(r + 4));
		resize(memory(vm), r, was, 0);
		put(p + S_SIZE, get(p) - was);
		put(p + S_COUNT, get(p + S_COUNT) - 1);
		changed(vm, p);
	}
	return NATIVE_OK;
}

NATIVE(storeIds) {   // the records' numbers, as they're kept
	STORE(p);
	uint32_t const count = p ? get(p + S_COUNT) : 0;
	Ref const made = newArray(vm, TYPE(T_INT, 1), (int32_t) count);
	if (made) {
		uint32_t length = 0, n = 0;
		uint8_t* const ids = arrayData(vm, made, &length);
		uint8_t* const end = p ? p + get(p) : NULL;
		for (uint8_t* r = p ? firstRecord(p) : NULL; r < end && n < length; r += RECORD_HEAD + four(get(r + 4)), n++) {
			uint32_t const id = get(r);
			memcpy(ids + 4 * n, &id, 4);
		}
	}
	args[0] = (int32_t) made;
	return made ? NATIVE_OK : NATIVE_THROW;
}

#define STORES "javax/microedition/rms/Stores."
const struct NativeName storeNatives[] = {
	{ STORES "open(Ljava/lang/String;Z)I", storeOpen },
	{ STORES "delete(Ljava/lang/String;)Z", storeDelete },
	{ STORES "name(I)Ljava/lang/String;", storeName },
	{ STORES "about(Ljava/lang/String;I)I", storeAbout },
	{ STORES "time(Ljava/lang/String;)J", storeTime },
	{ STORES "write(Ljava/lang/String;I[BII)I", storeWrite },
	{ STORES "size(Ljava/lang/String;I)I", storeSize },
	{ STORES "read(Ljava/lang/String;I[BI)V", storeRead },
	{ STORES "remove(Ljava/lang/String;I)Z", storeRemove },
	{ STORES "ids(Ljava/lang/String;)[I", storeIds },
	{ NULL, NULL },
};
