/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The phone's memory for files (JSR 75), only there for a game that uses it. The front end keeps it in a file:
//
//   "ARMF", the bytes in use after these twelve, how often it's changed
//   each file or folder: its size with this, modified (8), hidden, name's length, data's length, the name (UTF-8), to 4,
//   the data, to 4
//
// All in the low byte first. A name is the whole path from the root's, and a folder's ends with a /. As with the record
// stores, nothing it says is trusted.

#include "phone/phone.h"
#include "vm/internal.h"

#define NATIVE(name) static enum NativeDone name(struct Vm* vm, int32_t* args)
#define REF(n) ((Ref) args[n])
#define NOT_NULL(ref) do { if (!(ref)) return throwNew(vm, "java/lang/NullPointerException", NULL); } while (0)

enum { HEAD = 12, USED = 4, CHANGES = 8, F_SIZE = 0, F_TIME = 4, F_HIDDEN = 12, F_NAME = 16, F_DATA = 20, FILE_HEAD = 24, PATH_ROOM = 256 };

static uint32_t get(const uint8_t* p) { return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }
static void put(uint8_t* p, uint32_t v) { p[0] = (uint8_t) v, p[1] = (uint8_t) (v >> 8), p[2] = (uint8_t) (v >> 16), p[3] = (uint8_t) (v >> 24); }
static uint32_t four(uint32_t v) { return (v + 3) & ~3u; }

static uint32_t used(const uint8_t* m) {
	uint32_t const v = m ? get(m + USED) : 0;
	return v <= FILES_SIZE - HEAD ? v : 0;
}

static bool good(const uint8_t* p, uint32_t room) {
	if (room < FILE_HEAD) {
		return false;
	}
	uint32_t const size = get(p + F_SIZE), name = get(p + F_NAME), data = get(p + F_DATA);
	return size <= room && name && name < PATH_ROOM && data <= FILES_SIZE && size == FILE_HEAD + four(name) + four(data);
}

void filesCheck(uint8_t* m) {
	uint32_t const all = used(m);
	uint32_t at = 0;
	bool whole = !memcmp(m, "ARMF", 4) && all == get(m + USED);
	while (whole && at < all) {
		whole = good(m + HEAD + at, all - at);
		at += whole ? get(m + HEAD + at) : 0;
	}
	if (!whole) {
		memset(m, 0, FILES_SIZE);
		memcpy(m, "ARMF", 4);
	}
}

uint32_t filesChanges(const uint8_t* m) { return get(m + CHANGES); }
size_t filesLength(const uint8_t* m) { return HEAD + used(m); }

// The next one from at on, NULL past the last or at anything wrong
static uint8_t* next(uint8_t* m, uint32_t* at) {
	uint32_t const all = used(m);
	uint8_t* const p = m ? m + HEAD + *at : NULL;
	if (*at >= all || !good(p, all - *at)) {
		return NULL;
	}
	*at += get(p);
	return p;
}

static uint8_t* find(uint8_t* m, const char* path) {
	uint32_t const length = (uint32_t) strlen(path);
	uint32_t at = 0;
	uint8_t* p = next(m, &at);
	while (p && (get(p + F_NAME) != length || memcmp(p + FILE_HEAD, path, length))) {
		p = next(m, &at);
	}
	return p;
}

static uint8_t* dataOf(uint8_t* p) { return p + FILE_HEAD + four(get(p + F_NAME)); }

// Makes the bytes at a place in p, or all of p, into size ones, moving what's behind them; false when it doesn't fit
static bool resize(uint8_t* m, uint8_t* at, uint32_t was, uint32_t size) {
	uint32_t const all = used(m);
	uint8_t* const end = m + HEAD + all;
	if (size > was && size - was > FILES_SIZE - HEAD - all) {
		return false;
	}
	memmove(at + size, at + was, (size_t) (end - at - was));
	if (size < was) {
		memset(end - (was - size), 0, was - size);
	}
	put(m + USED, all + size - was);
	return true;
}

static void changed(struct Vm* vm, uint8_t* m, uint8_t* p) {
	if (p) {
		int64_t const at = nowMs(vm);
		put(p + F_TIME, (uint32_t) at);
		put(p + F_TIME + 4, (uint32_t) ((uint64_t) at >> 32));
	}
	put(m + CHANGES, get(m + CHANGES) + 1);
}

// The data's new length; what's added is 0
static bool setLength(uint8_t* m, uint8_t* p, uint32_t length) {
	uint32_t const was = get(p + F_DATA);
	uint8_t* const data = dataOf(p);
	if (length > FILES_SIZE || !resize(m, data, four(was), four(length))) {
		return false;
	}
	if (length > was) {
		memset(data + was, 0, four(length) - was);
	} else {
		memset(data + length, 0, four(length) - length);
	}
	put(p + F_DATA, length);
	put(p + F_SIZE, FILE_HEAD + four(get(p + F_NAME)) + four(length));
	return true;
}

#define PATH(p) char path[PATH_ROOM]; NOT_NULL(args[0]); stringText(vm, REF(0), path, sizeof(path)); \
	uint8_t* const m = phoneOf(vm)->files; uint8_t* const p = find(m, path)

NATIVE(filesAbout) {   // 0 its length, 1 whether it's hidden; -1 when it isn't there
	PATH(p);
	args[0] = !p ? -1 : args[1] ? get(p + F_HIDDEN) != 0 : (int32_t) get(p + F_DATA);
	return NATIVE_OK;
}

NATIVE(filesRoom) {   // 0 for all of the memory's, 1 for what's in use
	const uint8_t* const m = phoneOf(vm)->files;
	args[0] = !m ? 0 : args[0] ? (int32_t) used(m) : FILES_SIZE - HEAD;
	return NATIVE_OK;
}

NATIVE(filesTime) {
	PATH(p);
	setSlot64(args, p ? (int64_t) ((uint64_t) get(p + F_TIME + 4) << 32 | get(p + F_TIME)) : 0);
	return NATIVE_OK;
}

NATIVE(filesName) {   // the nth one's, null past the last
	uint8_t* const m = phoneOf(vm)->files;
	uint32_t at = 0;
	uint8_t* p = next(m, &at);
	for (int32_t n = args[0]; p && n > 0; n--) {
		p = next(m, &at);
	}
	args[0] = 0;
	if (p) {
		char name[PATH_ROOM] = { 0 };
		memcpy(name, p + FILE_HEAD, get(p + F_NAME));
		args[0] = (int32_t) newStringUtf(vm, name);
		return args[0] ? NATIVE_OK : NATIVE_THROW;
	}
	return NATIVE_OK;
}

NATIVE(filesMake) {   // false when there's no room
	PATH(p);
	uint32_t const length = (uint32_t) strlen(path), size = FILE_HEAD + four(length);
	uint8_t* const at = m ? m + HEAD + used(m) : NULL;
	args[0] = p != NULL;
	if (m && !p && length && resize(m, at, 0, size)) {
		memset(at, 0, size);
		put(at + F_SIZE, size);
		put(at + F_NAME, length);
		memcpy(at + FILE_HEAD, path, length);
		changed(vm, m, at);
		args[0] = 1;
	}
	return NATIVE_OK;
}

NATIVE(filesRemove) {
	PATH(p);
	if (p) {
		resize(m, p, get(p), 0);
		changed(vm, m, NULL);
	}
	return NATIVE_OK;
}

// A file to its new path, or a folder and all that's in it. False when there's no room
NATIVE(filesRename) {
	PATH(p);
	char to[PATH_ROOM];
	NOT_NULL(args[1]);
	stringText(vm, REF(1), to, sizeof(to));
	uint32_t const from = (uint32_t) strlen(path), length = (uint32_t) strlen(to);
	bool const folder = from && path[from - 1] == '/';
	args[0] = 0;
	if (!p || !length) {
		return NATIVE_OK;
	}
	uint32_t more = 0, at = 0;
	for (uint8_t* q = next(m, &at); q; q = next(m, &at)) {
		uint32_t const name = get(q + F_NAME);
		if (name >= from && !memcmp(q + FILE_HEAD, path, from) && (folder || name == from)) {
			if (name - from + length >= PATH_ROOM) {
				return NATIVE_OK;
			}
			more += length > from ? four(length - from) + 4 : 0;
		}
	}
	if (more > FILES_SIZE - HEAD - used(m)) {
		return NATIVE_OK;
	}
	at = 0;
	for (uint8_t* q = next(m, &at); q; q = next(m, &at)) {
		uint32_t const name = get(q + F_NAME), size = get(q);
		if (name >= from && !memcmp(q + FILE_HEAD, path, from) && (folder || name == from)) {
			char full[PATH_ROOM] = { 0 };
			uint32_t const now = name - from + length;
			memcpy(full, to, length);
			memcpy(full + length, q + FILE_HEAD + from, name - from);
			resize(m, q + FILE_HEAD, four(name), four(now));
			memcpy(q + FILE_HEAD, full, four(now));
			put(q + F_NAME, now);
			put(q, size - four(name) + four(now));
			at += four(now) - four(name);
		}
	}
	changed(vm, m, NULL);
	args[0] = 1;
	return NATIVE_OK;
}

NATIVE(filesHide) {
	PATH(p);
	if (p) {
		put(p + F_HIDDEN, args[1] != 0);
		changed(vm, m, p);
	}
	return NATIVE_OK;
}

// (path, at, bytes, from, count): how many there were to read, 0 at the end, -1 when it's gone
NATIVE(filesRead) {
	PATH(p);
	NOT_NULL(args[2]);
	uint32_t length = 0;
	uint8_t* const into = arrayData(vm, REF(2), &length);
	uint32_t const at = (uint32_t) args[1], from = (uint32_t) args[3], all = p ? get(p + F_DATA) : 0;
	uint32_t count = (uint32_t) args[4];
	args[0] = p ? 0 : -1;
	if (p && from <= length && count <= length - from && at < all) {
		count = count < all - at ? count : all - at;
		memcpy(into + from, dataOf(p) + at, count);
		vm->s->left -= (int32_t) (count >> 2) + 100;
		args[0] = (int32_t) count;
	}
	return NATIVE_OK;
}

NATIVE(filesWrite) {   // the same, over what's there and past its end. False when there's no room, or it's gone
	PATH(p);
	NOT_NULL(args[2]);
	uint32_t length = 0;
	const uint8_t* const data = arrayData(vm, REF(2), &length);
	uint32_t const at = (uint32_t) args[1], from = (uint32_t) args[3], count = (uint32_t) args[4];
	args[0] = 0;
	if (p && from <= length && count <= length - from && at <= get(p + F_DATA) && (at + count <= get(p + F_DATA) || setLength(m, p, at + count))) {
		memcpy(dataOf(p) + at, data + from, count);
		changed(vm, m, p);
		vm->s->left -= (int32_t) (count >> 2) + 200;
		args[0] = 1;
	}
	return NATIVE_OK;
}

NATIVE(filesCut) {
	PATH(p);
	if (p && (uint32_t) args[1] < get(p + F_DATA)) {
		setLength(m, p, (uint32_t) args[1]);
		changed(vm, m, p);
	}
	return NATIVE_OK;
}

const struct NativeName filesNatives[] = {
	{ "arq/Files.about(Ljava/lang/String;I)I", filesAbout },
	{ "arq/Files.room(I)I", filesRoom },
	{ "arq/Files.time(Ljava/lang/String;)J", filesTime },
	{ "arq/Files.name(I)Ljava/lang/String;", filesName },
	{ "arq/Files.make(Ljava/lang/String;)Z", filesMake },
	{ "arq/Files.remove(Ljava/lang/String;)V", filesRemove },
	{ "arq/Files.rename(Ljava/lang/String;Ljava/lang/String;)Z", filesRename },
	{ "arq/Files.hide(Ljava/lang/String;Z)V", filesHide },
	{ "arq/Files.read(Ljava/lang/String;I[BII)I", filesRead },
	{ "arq/Files.write(Ljava/lang/String;I[BII)Z", filesWrite },
	{ "arq/Files.cut(Ljava/lang/String;I)V", filesCut },
	{ NULL, NULL },
};
