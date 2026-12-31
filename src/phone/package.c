/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "phone/package.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

enum { MOST_FILE = 64 << 20 };

static uint8_t* unpack(mz_zip_archive* zip, int file, size_t* size) {
	mz_zip_archive_file_stat about;
	if (file < 0 || !mz_zip_reader_file_stat(zip, (mz_uint) file, &about) || about.m_uncomp_size > MOST_FILE) {
		return NULL;
	}
	*size = (size_t) about.m_uncomp_size;
	uint8_t* const data = malloc(*size + 1);
	if (data && !mz_zip_reader_extract_to_mem(zip, (mz_uint) file, data, *size, 0)) {
		free(data);
		return NULL;
	}
	if (data) {
		data[*size] = 0;
	}
	return data;
}

// The first file with the extension, -1 without one
static int findExtension(mz_zip_archive* zip, const char* extension) {
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(zip); i++) {
		char name[512];
		mz_zip_reader_get_filename(zip, i, name, sizeof(name));
		size_t const length = strlen(name), wanted = strlen(extension);
		if (length > wanted && !strcasecmp(name + length - wanted, extension) && strncmp(name, "__MACOSX/", 9)) {
			return (int) i;
		}
	}
	return -1;
}

// The first one, as a .jar can have two: some download sites put one of their own after the game's, and left things out
static int findManifest(mz_zip_archive* zip) {
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(zip); i++) {
		char name[32];      // (a longer name is cut short, and so isn't it)
		mz_zip_reader_get_filename(zip, i, name, sizeof(name));
		if (!strcasecmp(name, "META-INF/MANIFEST.MF")) {
			return (int) i;
		}
	}
	return -1;
}

// Text as strings read it: a mark of its encoding taken off the front, and the zeros a file can end with
static char* text(uint8_t* data, size_t size) {
	if (data && size >= 3 && !memcmp(data, "\xEF\xBB\xBF", 3)) {
		memmove(data, data + 3, size - 2);
	}
	return (char*) data;
}

// Some files have more than the .zip in them: what an upload was wrapped in, in front of it and after. Its places are then
// off by as much, so this leaves only the .zip
static void unwrap(const uint8_t** data, size_t* size) {
	static const uint8_t ending[4] = { 'P', 'K', 5, 6 }, first[4] = { 'P', 'K', 3, 4 };
	enum { ENDING = 22, LONGEST = ENDING + 65535 };
	for (size_t back = ENDING; back <= *size && back <= LONGEST; back++) {
		const uint8_t* const end = *data + *size - back;
		if (memcmp(end, ending, 4)) {
			continue;
		}
		size_t const at = *size - back, list = end[12] | end[13] << 8 | end[14] << 16 | (size_t) end[15] << 24;
		size_t const says = end[16] | end[17] << 8 | end[18] << 16 | (size_t) end[19] << 24;
		if (list < at && says < at - list && !memcmp(*data + (at - list - says), first, 4)) {   // (none in front: it's left as it is)
			size_t const before = at - list - says;
			*data += before;
			*size -= before + (back - ENDING);
		}
		return;
	}
}

bool packageOpen(struct Package* package, const uint8_t* data, size_t size, const char** error) {
	memset(package, 0, sizeof(*package));
	unwrap(&data, &size);
	mz_zip_archive zip = { 0 };
	if (!mz_zip_reader_init_mem(&zip, data, size, 0)) {
		*error = "this isn't a .jar or a .zip";
		return false;
	}
	int const inner = findExtension(&zip, ".jar");
	int const manifest = findManifest(&zip);
	size_t length = 0;
	if (manifest >= 0 || inner < 0) {
		// The .jar itself. (Phones took one without a manifest when it came with a .jad.)
		if (manifest >= 0 || findExtension(&zip, ".class") >= 0) {
			package->jar = malloc(size);
			package->jarSize = size;
			if (package->jar) {
				memcpy(package->jar, data, size);
			}
		}
		package->manifest = text(unpack(&zip, manifest, &length), length);
		*error = "there's no .jar in it";
	} else {
		package->jar = unpack(&zip, inner, &package->jarSize);
		package->descriptor = text(unpack(&zip, findExtension(&zip, ".jad"), &length), length);
		*error = "its .jar can't be read";
		mz_zip_archive jar = { 0 };
		if (package->jar && mz_zip_reader_init_mem(&jar, package->jar, package->jarSize, 0)) {
			package->manifest = text(unpack(&jar, findManifest(&jar), &length), length);
			mz_zip_reader_end(&jar);
		}
	}
	mz_zip_reader_end(&zip);
	if (!package->jar) {
		packageClose(package);
		return false;
	}
	return true;
}

void packageDescribe(struct Package* package, const uint8_t* jad, size_t size) {
	uint8_t* const copy = malloc(size + 1);
	if (copy) {
		memcpy(copy, jad, size);
		copy[size] = 0;
		free(package->descriptor);
		package->descriptor = text(copy, size);
	}
}

void packageClose(struct Package* package) {
	free(package->jar);
	free(package->descriptor);
	free(package->manifest);
	memset(package, 0, sizeof(*package));
}

// "Name: value" on a line of its own. A line that starts with a space carries on the one before.
static bool find(const char* text, const char* name, char* room, size_t size) {
	size_t const length = strlen(name);
	for (const char* line = text; line && *line;) {
		size_t const end = strcspn(line, "\r\n");
		const char* next = line + end;
		next += next[0] == '\r' && next[1] == '\n' ? 2 : *next ? 1 : 0;
		const char* colon = line + length;
		if (end > length && !strncasecmp(line, name, length)) {
			colon += strspn(colon, " \t");
			if (*colon == ':') {
				size_t at = 0;
				const char* from = colon + 1;
				from += strspn(from, " \t");
				for (;;) {
					for (; *from && *from != '\r' && *from != '\n'; from++) {
						if (at + 1 < size) {
							room[at++] = *from;
						}
					}
					from += from[0] == '\r' && from[1] == '\n' ? 2 : *from ? 1 : 0;
					if (*from != ' ') {
						break;
					}
					from++;
				}
				while (at && (room[at - 1] == ' ' || room[at - 1] == '\t')) {
					at--;
				}
				room[at] = 0;
				return true;
			}
		}
		line = next;
	}
	return false;
}

// What the .jad or the .jar says
static bool written(const struct Package* package, const char* name, char* room, size_t size) {
	return find(package->descriptor, name, room, size) || find(package->manifest, name, room, size);
}

static const struct { uint32_t size, jar, name; const char* value; } lost[] = {
#include "phone/lost.inc"
};

bool packageAttribute(const struct Package* package, const char* name, char* room, size_t size) {
	if (written(package, name, room, size)) {
		return true;
	}
	for (size_t i = 0; i < sizeof(lost) / sizeof(*lost); i++) {
		if (lost[i].size == package->jarSize && lost[i].name == mz_crc32(0, (const uint8_t*) name, strlen(name)) && lost[i].jar == mz_crc32(0, package->jar, package->jarSize)) {
			snprintf(room, size, "%s", lost[i].value);
			return true;
		}
	}
	return false;
}

void packageSums(const struct Package* package, uint32_t* jar, uint32_t* jad) {
	const char* const text = package->descriptor;
	*jar = (uint32_t) mz_crc32(MZ_CRC32_INIT, package->jar, package->jarSize);
	*jad = text ? (uint32_t) mz_crc32(MZ_CRC32_INIT, (const uint8_t*) text, strlen(text)) : 0;
}

// Whether a class has this name in it: just that, not as a part of another
static bool has(const uint8_t* d, size_t size, const char* word) {
	size_t const length = strlen(word);
	for (size_t at = 3; at + length <= size; at++) {
		if (d[at] == (uint8_t) *word && d[at - 3] == 1 && !d[at - 2] && d[at - 1] == length && !memcmp(d + at, word, length)) {
			return true;
		}
	}
	return false;
}

enum Touch packageTouch(const struct Package* package) {
	static const char* const keys[] = { "keyPressed", "keyReleased", "keyRepeated", "getKeyStates" };
	mz_zip_archive zip = { 0 };
	bool touch = false, key = false;
	if (!mz_zip_reader_init_mem(&zip, package->jar, package->jarSize, 0)) {
		return TOUCH_NONE;
	}
	for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip) && !(key && touch); i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_uncomp_size > 1 << 20 || !strstr(about.m_filename, ".class")) {
			continue;
		}
		size_t const size = (size_t) about.m_uncomp_size;
		uint8_t* const d = malloc(size + 1);
		if (d && mz_zip_reader_extract_to_mem(&zip, i, d, size, 0)) {
			touch |= has(d, size, "pointerPressed") || has(d, size, "pointerReleased");
			for (int k = 0; k < 4 && !key; k++) {
				key = has(d, size, keys[k]);
			}
		}
		free(d);
	}
	mz_zip_reader_end(&zip);
	return !touch ? TOUCH_NONE : key ? TOUCH_TOO : TOUCH_ONLY;
}
