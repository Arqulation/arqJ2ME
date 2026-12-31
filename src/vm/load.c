/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The program: the class library's and the game's class files read, numbered and tied together, all of them
// when the game loads. The numbers come only from the files, so save states and netplay can go by them.

#include "internal.h"

#include "miniz.h"

#include <stdio.h>
#include <stdlib.h>

enum { MOST_CLASSES = 0x7FFF, MOST_FILE = 32 << 20, MOST_FILES = 128 << 20 };

struct VmFile {
	const char* name;
	const uint8_t* data;
	size_t size;
	bool library;
};

struct Symbol {
	const char* text;
	uint32_t length, hash;
	struct Class* class;        // the one of this name
	int32_t literal;            // the string constant of this text, -1 for none
};

// --- Memory for the program: pages in a list, all freed together

struct Page { struct Page* next; size_t at, size; };

void* vmAlloc(struct Vm* vm, size_t size) {
	enum { PAGE = 256 << 10, START = (sizeof(struct Page) + 15) & ~15u };
	size = (size + 15) & ~(size_t) 15;
	struct Page* page = vm->memory;
	if (!page || page->size - page->at < size) {
		size_t const whole = START + (size > PAGE / 4 ? size : PAGE);
		struct Page* const fresh = calloc(1, whole);
		if (!fresh) {
			return NULL;
		}
		fresh->at = START;
		fresh->size = whole;
		// A page made for one big thing goes behind the one being filled
		if (page && size > PAGE / 4) {
			fresh->next = page->next;
			page->next = fresh;
		} else {
			fresh->next = page;
			vm->memory = fresh;
		}
		page = fresh;
	}
	void* const p = (uint8_t*) page + page->at;
	page->at += size;
	return p;
}

void freeProgram(struct Vm* vm) {
	for (struct Page* p = vm->memory; p;) {
		struct Page* const next = p->next;
		free(p);
		p = next;
	}
	vm->memory = NULL;
	free(vm->symbols);
	vm->symbols = NULL;
}

// --- Symbols

static uint32_t hashText(const char* text, size_t length) {
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < length; i++) {
		h = (h ^ (uint8_t) text[i]) * 16777619u;
	}
	return h;
}

static struct Symbol* symbolSlot(const struct Vm* vm, const char* text, size_t length, uint32_t hash) {
	if (!vm->symbolRoom) {
		return NULL;
	}
	uint32_t i = hash & (vm->symbolRoom - 1);
	while (vm->symbols[i].text && (vm->symbols[i].hash != hash || vm->symbols[i].length != length || memcmp(vm->symbols[i].text, text, length))) {
		i = (i + 1) & (vm->symbolRoom - 1);
	}
	return &vm->symbols[i];
}

static struct Symbol* symbolOf(struct Vm* vm, const char* text, size_t length) {
	if (vm->symbolCount * 2 >= vm->symbolRoom) {
		uint32_t const room = vm->symbolRoom ? vm->symbolRoom * 2 : 4096;
		struct Symbol* const old = vm->symbols;
		uint32_t const oldRoom = vm->symbolRoom;
		struct Symbol* const fresh = calloc(room, sizeof(*fresh));
		if (!fresh) {
			return NULL;
		}
		vm->symbols = fresh;
		vm->symbolRoom = room;
		for (uint32_t i = 0; i < oldRoom; i++) {
			if (old[i].text) {
				*symbolSlot(vm, old[i].text, old[i].length, old[i].hash) = old[i];
			}
		}
		free(old);
	}
	uint32_t const hash = hashText(text, length);
	struct Symbol* const s = symbolSlot(vm, text, length, hash);
	if (!s->text) {
		char* const copy = vmAlloc(vm, length + 1);
		if (!copy) {
			return NULL;
		}
		memcpy(copy, text, length);
		*s = (struct Symbol) { .text = copy, .length = (uint32_t) length, .hash = hash, .literal = -1 };
		vm->symbolCount++;
	}
	return s;
}

const char* symbol(struct Vm* vm, const char* text, size_t length) {
	const struct Symbol* const s = symbolOf(vm, text, length);
	return s ? s->text : NULL;
}

// Siemens had these packages under names of its own before the phones had MIDP 2.0
static const char* const others[][2] = {
	{ "com/siemens/mp/color_game/", "javax/microedition/lcdui/game/" },
	{ "com/siemens/mp/media/", "javax/microedition/media/" },
	{ NULL, NULL },
};

// A name or a type out of a class file, with those packages' names made the standard ones
const char* standardName(struct Vm* vm, const char* text, size_t length) {
	for (int i = 0; others[i][0]; i++) {
		size_t const old = strlen(others[i][0]), fresh = strlen(others[i][1]);
		size_t first = 0;
		while (first + old <= length && memcmp(text + first, others[i][0], old)) {
			first++;
		}
		if (first + old > length) {
			continue;
		}
		char* const out = malloc(length / old * fresh + length + 1);
		if (!out) {
			return NULL;
		}
		size_t made = 0;
		for (size_t at = 0; at < length;) {
			if (length - at >= old && !memcmp(text + at, others[i][0], old)) {
				memcpy(out + made, others[i][1], fresh);
				made += fresh;
				at += old;
			} else {
				out[made++] = text[at++];
			}
		}
		const char* const s = symbol(vm, out, made);
		free(out);
		return s;
	}
	return symbol(vm, text, length);
}

const char* findSymbol(const struct Vm* vm, const char* text, size_t length) {
	const struct Symbol* const s = symbolSlot(vm, text, length, hashText(text, length));
	return s ? s->text : NULL;
}

struct Class* findClass(const struct Vm* vm, const char* name) {
	const struct Symbol* const s = symbolSlot(vm, name, strlen(name), hashText(name, strlen(name)));
	return s && s->class && !s->class->hidden ? s->class : NULL;
}

uint32_t findType(const struct Vm* vm, const char* name, size_t length) {
	unsigned dims = 0;
	while (dims < length && name[dims] == '[') {
		dims++;
	}
	if (dims > 255) {
		return TYPE_NONE;
	}
	if (dims) {
		name += dims;
		length -= dims;
		if (length == 1) {
			static const char letters[] = "?ZCFDBSIJ";
			const char* const at = strchr(letters, *name);
			return at && *name && at > letters ? TYPE(at - letters, dims) : TYPE_NONE;
		}
		if (length < 3 || name[0] != 'L' || name[length - 1] != ';') {
			return TYPE_NONE;
		}
		name++;
		length -= 2;
	}
	const struct Symbol* const s = symbolSlot(vm, name, length, hashText(name, length));
	return s && s->class && !s->class->hidden && !s->class->broken ? TYPE(s->class->id, dims) : TYPE_NONE;
}

// --- Files in the .jar

static bool openJar(struct Vm* vm, const uint8_t* data, size_t size, bool library) {
	mz_zip_archive zip = { 0 };
	if (!mz_zip_reader_init_mem(&zip, data, size, 0)) {
		return false;
	}
	mz_uint const count = mz_zip_reader_get_num_files(&zip);
	struct VmFile* const files = vmAlloc(vm, (vm->fileCount + (size_t) count) * sizeof(*files));
	if (!files) {
		mz_zip_reader_end(&zip);
		return false;
	}
	if (vm->fileCount) {
		memcpy(files, vm->files, (size_t) vm->fileCount * sizeof(*files));
	}
	vm->files = files;
	size_t whole = 0;
	for (mz_uint i = 0; i < count; i++) {
		mz_zip_archive_file_stat about;
		if (!mz_zip_reader_file_stat(&zip, i, &about) || about.m_is_directory || about.m_uncomp_size > MOST_FILE) {
			continue;
		}
		size_t const length = (size_t) about.m_uncomp_size;
		whole += length;
		uint8_t* const bytes = whole <= MOST_FILES ? vmAlloc(vm, length + 1) : NULL;
		if (!bytes) {
			break;
		}
		// (A file whose checksum is wrong was still good enough for the phones)
		if (!mz_zip_reader_extract_to_mem(&zip, i, bytes, length, 0) && mz_zip_get_last_error(&zip) != MZ_ZIP_CRC_CHECK_FAILED) {
			vmLog(vm, "%s in the .jar can't be read", about.m_filename);
			continue;
		}
		const char* const path = about.m_filename + strspn(about.m_filename, "/");   // (some .jars have a / in front)
		const char* const name = symbol(vm, path, strlen(path));
		vm->files[vm->fileCount++] = (struct VmFile) { .name = name, .data = bytes, .size = length, .library = library };
	}
	mz_zip_reader_end(&zip);
	return true;
}

int vmResourceIndex(struct Vm* vm, const char* name) {
	const char* const s = findSymbol(vm, name, strlen(name));
	for (int i = vm->fileCount - 1; s && i >= 0; i--) {
		if (vm->files[i].name == s && !vm->files[i].library) {
			return i;
		}
	}
	return -1;
}

static char small(char c) { return c >= 'A' && c <= 'Z' ? (char) (c + 'a' - 'A') : c; }

// One whose name has other capitals: one game in 200 asks for a file that way, so some phones can't have minded
int vmResourceLike(const struct Vm* vm, const char* name) {
	for (int i = vm->fileCount - 1; i >= 0; i--) {
		const char* const has = vm->files[i].name;
		size_t at = 0;
		while (has[at] && small(has[at]) == small(name[at])) {
			at++;
		}
		if (!has[at] && !name[at] && !vm->files[i].library) {
			return i;
		}
	}
	return -1;
}

const uint8_t* vmResource(struct Vm* vm, const char* name, size_t* size) {
	int const i = vmResourceIndex(vm, name);
	if (i < 0) {
		return NULL;
	}
	*size = vm->files[i].size;
	return vm->files[i].data;
}

const uint8_t* resourceData(const struct Vm* vm, int index, size_t* size) {
	if (index < 0 || index >= vm->fileCount || vm->files[index].library) {
		return NULL;
	}
	*size = vm->files[index].size;
	return vm->files[index].data;
}

// --- A class file

struct Reader { const uint8_t* at; const uint8_t* end; bool bad; };

static uint32_t take(struct Reader* r, int bytes) {
	if (r->end - r->at < bytes) {
		r->bad = true;
		r->at = r->end;
		return 0;
	}
	uint32_t v = 0;
	for (int i = 0; i < bytes; i++) {
		v = v << 8 | *r->at++;
	}
	return v;
}

static const uint8_t* skip(struct Reader* r, uint32_t bytes) {
	const uint8_t* const at = r->at;
	if ((size_t) (r->end - r->at) < bytes) {
		r->bad = true;
		r->at = r->end;
		return NULL;
	}
	r->at += bytes;
	return at;
}

static const char* textAt(const struct Class* c, uint32_t index) {
	return index && index < c->constantCount && c->constants[index].tag == 1 ? c->constants[index].v.s : NULL;
}

static const char* classNameAt(const struct Class* c, uint32_t index) {
	return index && index < c->constantCount && c->constants[index].tag == 7 ? textAt(c, c->constants[index].a) : NULL;
}

static bool readConstants(struct Vm* vm, struct Class* c, struct Reader* r) {
	c->constantCount = (uint16_t) take(r, 2);
	c->constants = vmAlloc(vm, (c->constantCount + 1u) * sizeof(*c->constants));
	for (uint32_t i = 1; c->constants && i < c->constantCount && !r->bad; i++) {
		struct Const* const k = &c->constants[i];
		k->tag = (uint8_t) take(r, 1);
		switch (k->tag) {
		case 1: {
			uint32_t const length = take(r, 2);
			const uint8_t* const text = skip(r, length);
			k->v.s = text ? standardName(vm, (const char*) text, length) : NULL;
			r->bad |= !k->v.s;
			break;
		}
		case 3: case 4:
			k->v.i = (int32_t) take(r, 4);
			break;
		case 5: case 6: {
			uint64_t const high = take(r, 4);
			k->v.l = (int64_t) (high << 32 | take(r, 4));
			i++;
			break;
		}
		case 7: case 8: case 16:
			k->a = (uint16_t) take(r, 2);
			break;
		case 9: case 10: case 11: case 12: case 18:
			k->a = (uint16_t) take(r, 2);
			k->b = (uint16_t) take(r, 2);
			break;
		case 15:
			take(r, 3);
			break;
		default:
			return false;
		}
	}
	return c->constants && !r->bad;
}

// The slots a method's arguments take, and the letter of what it returns; -1 for a bad descriptor
static int readDescriptor(const char* d, char* returns) {
	int slots = 0;
	if (*d++ != '(') {
		return -1;
	}
	while (*d != ')') {
		slots += *d == 'J' || *d == 'D' ? 2 : 1;   // (an array's a reference, one)
		while (*d == '[') {
			d++;
		}
		if (*d == 'L') {
			d = strchr(d, ';');
		} else if (!*d || !strchr("BCDFIJSZ", *d)) {
			return -1;
		}
		if (!d) {
			return -1;
		}
		d++;
	}
	*returns = d[1];
	return d[1] && strchr("BCDFIJSZVL[", d[1]) && slots <= 255 ? slots : -1;
}

static bool readCode(struct Vm* vm, struct Class* c, struct Method* m, struct Reader* r) {
	m->maxStack = (uint16_t) take(r, 2);
	m->maxLocals = (uint16_t) take(r, 2);
	m->codeLength = take(r, 4);
	m->original = skip(r, m->codeLength);
	if (!m->original || !m->codeLength || m->codeLength > 0xFFFF) {
		return false;
	}
	m->handlerCount = (uint16_t) take(r, 2);
	m->handlers = vmAlloc(vm, m->handlerCount * sizeof(*m->handlers));
	for (int i = 0; m->handlers && i < m->handlerCount; i++) {
		m->handlers[i].start = (uint16_t) take(r, 2);
		m->handlers[i].end = (uint16_t) take(r, 2);
		m->handlers[i].target = (uint16_t) take(r, 2);
		m->handlers[i].type = (uint16_t) take(r, 2);
	}
	for (uint32_t n = take(r, 2); n && !r->bad; n--) {
		const char* const name = textAt(c, take(r, 2));
		uint32_t const size = take(r, 4);
		const uint8_t* const data = skip(r, size);
		if (data && name && !strcmp(name, "LineNumberTable") && size >= 2 && !m->lines) {
			m->lineCount = (uint16_t) (data[0] << 8 | data[1]);
			m->lines = data + 2;
			if (m->lineCount * 4u + 2 > size) {
				m->lineCount = 0;
			}
		}
	}
	return !r->bad;
}

static bool readClass(struct Vm* vm, struct Class* c) {
	struct Reader r = { c->file, c->file + c->fileSize, false };
	if (take(&r, 4) != 0xCAFEBABE) {
		return false;
	}
	take(&r, 4);
	if (!readConstants(vm, c, &r)) {
		return false;
	}
	c->flags = (uint16_t) take(&r, 2);
	c->name = classNameAt(c, take(&r, 2));
	uint32_t const super = take(&r, 2);
	c->superName = super ? classNameAt(c, super) : NULL;
	c->directInterfaces = (uint16_t) take(&r, 2);
	c->interfaceList = skip(&r, c->directInterfaces * 2u);
	if (!c->name || (super && !c->superName)) {
		return false;
	}
	c->fieldCount = (uint16_t) take(&r, 2);
	c->fields = vmAlloc(vm, c->fieldCount * sizeof(*c->fields));
	for (int i = 0; i < c->fieldCount && !r.bad && c->fields; i++) {
		struct Field* const f = &c->fields[i];
		f->owner = c;
		f->flags = (uint16_t) take(&r, 2);
		f->name = textAt(c, take(&r, 2));
		f->desc = textAt(c, take(&r, 2));
		for (uint32_t n = take(&r, 2); n && !r.bad; n--) {
			const char* const name = textAt(c, take(&r, 2));
			uint32_t const size = take(&r, 4);
			const uint8_t* const data = skip(&r, size);
			if (data && name && size == 2 && !strcmp(name, "ConstantValue")) {
				f->constant = (uint16_t) (data[0] << 8 | data[1]);
			}
		}
		if (!f->name || !f->desc || !strchr("BCDFIJSZL[", f->desc[0]) || !f->desc[0]) {
			return false;
		}
	}
	c->methodCount = (uint16_t) take(&r, 2);
	c->methods = vmAlloc(vm, c->methodCount * sizeof(*c->methods));
	for (int i = 0; i < c->methodCount && !r.bad && c->methods; i++) {
		struct Method* const m = &c->methods[i];
		m->owner = c;
		m->index = -1;
		m->flags = (uint16_t) take(&r, 2);
		m->name = textAt(c, take(&r, 2));
		m->desc = textAt(c, take(&r, 2));
		if (!m->name || !m->desc) {
			return false;
		}
		if (!strcmp(m->name, "<clinit>")) {
			m->flags |= ACC_STATIC;   // (it is one, whatever its flags say)
		}
		int const slots = readDescriptor(m->desc, &m->returns) + !(m->flags & ACC_STATIC);
		if (slots < !(m->flags & ACC_STATIC) || slots > 255) {
			return false;
		}
		m->argSlots = (uint8_t) slots;
		for (uint32_t n = take(&r, 2); n && !r.bad; n--) {
			const char* const name = textAt(c, take(&r, 2));
			uint32_t const size = take(&r, 4);
			struct Reader part = { r.at, r.at, false };
			if (skip(&r, size)) {
				part.end = r.at;
				if (name && !strcmp(name, "Code") && !m->original && !readCode(vm, c, m, &part)) {
					return false;
				}
			}
		}
		if (!m->original && !(m->flags & (ACC_ABSTRACT | ACC_NATIVE))) {
			return false;
		}
	}
	return !r.bad && c->fields && c->methods;
}

// Resolves each string constant to its number: the same text is the same string everywhere
static void numberLiterals(struct Vm* vm, struct Class* c) {
	for (uint32_t i = 1; i < c->constantCount; i++) {
		struct Const* const k = &c->constants[i];
		if (k->tag == 8) {
			const char* const text = textAt(c, k->a);
			struct Symbol* const s = text ? symbolOf(vm, text, strlen(text)) : NULL;
			if (!s) {
				k->tag = 0;
				continue;
			}
			if (s->literal < 0) {
				s->literal = (int32_t) vm->literalCount++;
			}
			k->v.literal = (uint32_t) s->literal;
		}
	}
}

int32_t literalNumber(const struct Vm* vm, const char* text, size_t length) {
	const struct Symbol* const s = symbolSlot(vm, text, length, hashText(text, length));
	return s && s->text ? s->literal : -1;
}

// --- Tying the classes together

struct Method* findMethod(const struct Class* c, const char* name, const char* desc) {
	for (const struct Class* k = c; k; k = k->super) {
		for (int i = 0; i < k->methodCount; i++) {
			if (k->methods[i].name == name && k->methods[i].desc == desc) {
				return &k->methods[i];
			}
		}
	}
	for (int n = 0; n < c->interfaceCount; n++) {
		const struct Class* const k = c->interfaces[n];
		for (int i = 0; i < k->methodCount; i++) {
			if (k->methods[i].name == name && k->methods[i].desc == desc) {
				return &k->methods[i];
			}
		}
	}
	return NULL;
}

struct Method* findMethodText(const struct Vm* vm, const struct Class* c, const char* name, const char* desc) {
	const char* const n = findSymbol(vm, name, strlen(name));
	const char* const d = findSymbol(vm, desc, strlen(desc));
	return c && n && d ? findMethod(c, n, d) : NULL;
}

struct Field* findField(const struct Class* c, const char* name, const char* desc) {
	for (const struct Class* k = c; k; k = k->super) {
		for (int i = 0; i < k->fieldCount; i++) {
			if (k->fields[i].name == name && k->fields[i].desc == desc) {
				return &k->fields[i];
			}
		}
	}
	for (int n = 0; n < c->interfaceCount; n++) {
		const struct Class* const k = c->interfaces[n];
		for (int i = 0; i < k->fieldCount; i++) {
			if (k->fields[i].name == name && k->fields[i].desc == desc) {
				return &k->fields[i];
			}
		}
	}
	return NULL;
}

static bool overrides(const struct Method* m) {
	return !(m->flags & (ACC_STATIC | ACC_PRIVATE)) && m->name[0] != '<';
}

static bool samePackage(const struct Class* a, const struct Class* b) {
	const char* const x = strrchr(a->name, '/');
	const char* const y = strrchr(b->name, '/');
	return a == b || (x && y ? x - a->name == y - b->name && !memcmp(a->name, b->name, (size_t) (x - a->name)) : x == y);
}

// A method of the phone's own that a game can't know of. A game that happens to have one of the same name keeps both:
// ours goes on calling ours.
static bool hidden(const struct Method* m, const struct Class* from) {
	return !(m->flags & ACC_PUBLIC) && (!(m->flags & ACC_PROTECTED) || (m->flags & ACC_FINAL)) && !samePackage(m->owner, from);
}

// Puts m in a class's table, over the one it overrides
static void place(struct Class* c, struct Method* m, bool overriding) {
	for (uint32_t i = 0; i < c->tableCount; i++) {
		if (c->table[i]->name == m->name && c->table[i]->desc == m->desc && !hidden(c->table[i], m->owner)) {
			if (overriding) {
				m->index = (int32_t) i;
				c->table[i] = m;
			}
			return;
		}
	}
	if (overriding) {
		m->index = (int32_t) c->tableCount;
	}
	c->table[c->tableCount++] = m;
}

static void addInterface(struct Class* c, struct Class* i) {
	for (int n = 0; n < c->interfaceCount; n++) {
		if (c->interfaces[n] == i) {
			return;
		}
	}
	c->interfaces[c->interfaceCount++] = i;
}

static bool linkClass(struct Vm* vm, struct Class* c) {
	if (c->linked || c->broken) {
		return !c->broken;
	}
	c->broken = true;   // (until it's done; a class that is its own superclass stays so)
	if (c->linking) {
		return false;
	}
	c->linking = true;
	if (c->superName) {
		struct Class* const super = findClass(vm, c->superName);
		if (!super || !linkClass(vm, super) || (super->flags & ACC_INTERFACE)) {
			vmLog(vm, "%s needs the class %s, which isn't there", c->name, c->superName);
			return false;
		}
		c->super = super;
	} else if (strcmp(c->name, "java/lang/Object")) {
		return false;
	}
	size_t room = c->super ? c->super->interfaceCount : 0;
	struct Class** const direct = vmAlloc(vm, (c->directInterfaces + 1u) * sizeof(*direct));
	if (!direct) {
		return false;
	}
	for (int i = 0; i < c->directInterfaces; i++) {
		const char* const name = classNameAt(c, (uint32_t) (c->interfaceList[i * 2] << 8 | c->interfaceList[i * 2 + 1]));
		direct[i] = name ? findClass(vm, name) : NULL;
		if (!direct[i] || !linkClass(vm, direct[i])) {
			vmLog(vm, "%s needs the interface %s, which isn't there", c->name, name ? name : "?");
			return false;
		}
		room += 1u + direct[i]->interfaceCount;
	}
	c->interfaces = vmAlloc(vm, (room + 1) * sizeof(*c->interfaces));
	if (!c->interfaces || room > 0xFFFF) {
		return false;
	}
	for (int i = 0; c->super && i < c->super->interfaceCount; i++) {
		addInterface(c, c->super->interfaces[i]);
	}
	for (int i = 0; i < c->directInterfaces; i++) {
		addInterface(c, direct[i]);
		for (int n = 0; n < direct[i]->interfaceCount; n++) {
			addInterface(c, direct[i]->interfaces[n]);
		}
	}
	c->depth = c->super ? (uint16_t) (c->super->depth + 1) : 0;
	// Where the fields are: its superclass's first
	uint32_t at = c->super ? c->super->size : OBJECT_HEADER;
	uint32_t refs = c->super ? c->super->refCount : 0;
	c->refs = vmAlloc(vm, (refs + c->fieldCount + 1u) * sizeof(*c->refs));
	if (!c->refs) {
		return false;
	}
	for (uint32_t i = 0; i < refs; i++) {
		c->refs[i] = c->super->refs[i];
	}
	for (int i = 0; i < c->fieldCount; i++) {
		struct Field* const f = &c->fields[i];
		uint32_t const slots = f->desc[0] == 'J' || f->desc[0] == 'D' ? 2 : 1;
		if (f->flags & ACC_STATIC) {
			f->at = vm->staticCount;
			vm->staticCount += slots;
		} else {
			f->at = at;
			at += slots * 4;
			if (f->desc[0] == 'L' || f->desc[0] == '[') {
				c->refs[refs++] = f->at;
			}
		}
	}
	if (at > 0xFFFF) {
		return false;
	}
	c->size = at;
	c->refCount = refs;
	// What virtual calls reach. An interface's methods its class doesn't have get a place too, for calls
	// through an abstract class.
	uint32_t table = c->super ? c->super->tableCount : 0;
	for (int i = 0; i < c->interfaceCount; i++) {
		table += c->interfaces[i]->methodCount;
	}
	c->table = vmAlloc(vm, (table + c->methodCount + 1u) * sizeof(*c->table));
	if (!c->table) {
		return false;
	}
	for (uint32_t i = 0; c->super && i < c->super->tableCount; i++) {
		c->table[c->tableCount++] = c->super->table[i];
	}
	for (int i = 0; i < c->methodCount; i++) {
		struct Method* const m = &c->methods[i];
		if (!(c->flags & ACC_INTERFACE) && overrides(m)) {
			place(c, m, true);
		}
		if (!strcmp(m->name, "<clinit>") && !strcmp(m->desc, "()V")) {
			c->initializer = m;
		}
	}
	for (int i = 0; !(c->flags & ACC_INTERFACE) && i < c->interfaceCount; i++) {
		for (int n = 0; n < c->interfaces[i]->methodCount; n++) {
			if (overrides(&c->interfaces[i]->methods[n])) {
				place(c, &c->interfaces[i]->methods[n], false);
			}
		}
	}
	c->broken = false;
	c->linked = true;
	return true;
}

bool isSubclass(const struct Class* c, const struct Class* of) {
	if (of->flags & ACC_INTERFACE) {
		for (int i = 0; i < c->interfaceCount; i++) {
			if (c->interfaces[i] == of) {
				return true;
			}
		}
		return c == of;
	}
	while (c->depth > of->depth) {
		c = c->super;
	}
	return c == of;
}

bool isAssignable(const struct Vm* vm, uint32_t type, uint32_t to) {
	if (type == to) {
		return true;
	}
	unsigned const dims = TYPE_DIMS(type), toDims = TYPE_DIMS(to);
	uint32_t const id = TYPE_ID(type), toId = TYPE_ID(to);
	if (toId < FIRST_CLASS || dims < toDims) {
		return false;
	}
	const struct Class* const target = vm->classes[toId & vm->classMask];
	if (dims > toDims) {
		return target == vm->object;
	}
	return id >= FIRST_CLASS && isSubclass(vm->classes[id & vm->classMask], target);
}

void typeName(const struct Vm* vm, uint32_t type, char* text, size_t size) {
	unsigned const dims = TYPE_DIMS(type);
	uint32_t const id = TYPE_ID(type);
	static const char letters[] = "?ZCFDBSIJV";
	static const char* const names[] = { "?", "boolean", "char", "float", "double", "byte", "short", "int", "long", "void" };
	size_t n = 0;
	for (unsigned i = 0; i < dims && n + 1 < size; i++) {
		text[n++] = '[';
	}
	if (id < FIRST_CLASS) {
		snprintf(text + n, size - n, dims ? "%.1s" : "%s", dims ? &letters[id <= T_VOID ? id : 0] : names[id <= T_VOID ? id : 0]);
	} else {
		snprintf(text + n, size - n, dims ? "L%s;" : "%s", vm->classes[id & vm->classMask]->name);
	}
	for (char* c = text; *c; c++) {
		*c = *c == '/' ? '.' : *c;
	}
}

static Native findNative(const struct Vm* vm, const struct Method* m) {
	char name[512];
	snprintf(name, sizeof(name), "%s.%s%s", m->owner->name, m->name, m->desc);
	for (size_t i = 0; i < sizeof(vm->natives) / sizeof(*vm->natives) && vm->natives[i]; i++) {
		for (const struct NativeName* n = vm->natives[i]; n->name; n++) {
			if (!strcmp(n->name, name)) {
				return n->call;
			}
		}
	}
	return NULL;
}

static bool fail(struct Vm* vm, const char* what) {
	snprintf(vm->error, sizeof(vm->error), "%s", what);
	return false;
}

static bool wellKnown(struct Vm* vm) {
	struct { struct Class** to; const char* name; } const classes[] = {
		{ &vm->object, "java/lang/Object" }, { &vm->string, "java/lang/String" }, { &vm->classClass, "java/lang/Class" },
		{ &vm->thread, "java/lang/Thread" }, { &vm->throwable, "java/lang/Throwable" },
	};
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		*classes[i].to = findClass(vm, classes[i].name);
		if (!*classes[i].to || (*classes[i].to)->broken) {
			return false;
		}
	}
	struct Class* const weak = findClass(vm, "java/lang/ref/WeakReference");
	struct Class* const reference = findClass(vm, "java/lang/ref/Reference");
	if (!weak || !reference) {
		return false;
	}
	struct { uint32_t* to; struct Class* of; const char* name; const char* desc; } const fields[] = {
		{ &vm->stringValue, vm->string, "value", "[C" }, { &vm->stringOffset, vm->string, "offset", "I" },
		{ &vm->stringCount, vm->string, "count", "I" }, { &vm->threadSlot, vm->thread, "slot", "I" },
		{ &vm->threadPriority, vm->thread, "priority", "I" },
		{ &vm->throwableMessage, vm->throwable, "message", "Ljava/lang/String;" }, { &vm->throwableTrace, vm->throwable, "trace", "[I" },
		{ &vm->classType, vm->classClass, "type", "I" }, { &vm->weakReferent, reference, "referent", "Ljava/lang/Object;" },
	};
	for (size_t i = 0; i < sizeof(fields) / sizeof(*fields); i++) {
		const char* const name = findSymbol(vm, fields[i].name, strlen(fields[i].name));
		const char* const desc = findSymbol(vm, fields[i].desc, strlen(fields[i].desc));
		const struct Field* const f = name && desc ? findField(fields[i].of, name, desc) : NULL;
		if (!f) {
			return false;
		}
		*fields[i].to = f->at;
	}
	for (uint32_t i = FIRST_CLASS; i < vm->classCount; i++) {
		struct Class* const c = vm->classes[i];
		c->throwable = c->linked && isSubclass(c, vm->throwable);
		c->weak = c->linked && isSubclass(c, weak);
	}
	vm->run = findMethodText(vm, vm->thread, "enter", "()V");
	return vm->run != NULL;
}

// Games moved to another maker's phone bring that maker's classes along, written anew over the ones the new phone has.
// One of them then extends a class of the game's own, which the game counts on, and all of them are used in place of
// the library's. Copies that don't are most often the empty ones games are compiled against, and stay out.
static bool ownMaker(const struct Vm* vm, const struct Class* copies) {
	for (const struct Class* c = copies; c; c = c->next) {
		const struct Class* const super = c->superName ? findClass(vm, c->superName) : NULL;
		if (super && !super->library) {
			return true;
		}
	}
	return false;
}

bool loadProgram(struct Vm* vm, const struct VmConfig* config) {
	if (!openJar(vm, libraryJar, librarySize, true)) {
		return fail(vm, "the class library can't be read");
	}
	if (config->jar && !openJar(vm, config->jar, config->jarSize, false)) {
		return fail(vm, "the .jar can't be read");
	}
	uint32_t count = FIRST_CLASS;
	for (int i = 0; i < vm->fileCount; i++) {
		size_t const n = strlen(vm->files[i].name);
		count += n > 6 && !strcmp(vm->files[i].name + n - 6, ".class");
	}
	if (count > MOST_CLASSES) {
		return fail(vm, "the .jar has too many classes");
	}
	uint32_t room = 64;
	while (room <= count) {
		room *= 2;
	}
	vm->classes = vmAlloc(vm, room * sizeof(*vm->classes));
	if (!vm->classes) {
		return fail(vm, "out of memory");
	}
	vm->classMask = room - 1;
	vm->classCount = FIRST_CLASS;
	struct Class* copies = NULL;   // the game's, of classes the library has
	for (int i = 0; i < vm->fileCount; i++) {
		const struct VmFile* const file = &vm->files[i];
		size_t const n = strlen(file->name);
		if (n <= 6 || strcmp(file->name + n - 6, ".class")) {
			continue;
		}
		struct Class* const c = vmAlloc(vm, sizeof(*c));
		if (!c) {
			return fail(vm, "out of memory");
		}
		c->file = file->data;
		c->fileSize = (uint32_t) file->size;
		c->library = file->library;
		if (!readClass(vm, c)) {
			vmLog(vm, "%s isn't a class file the machine can read", file->name);
			continue;
		}
		struct Symbol* const s = symbolOf(vm, c->name, strlen(c->name));
		if (!s) {
			return fail(vm, "out of memory");
		}
		// A game can't bring its own copy of a class the phone has, but for a maker's: see ownMaker()
		if ((s->class && !s->class->hidden) || (!c->library && !strncmp(c->name, "java/", 5))) {
			if (!c->library && s->class && s->class->library && strncmp(c->name, "java", 4)) {
				c->next = copies;
				copies = c;
			}
			continue;
		}
		s->class = c;
		c->id = vm->classCount;
		vm->classes[vm->classCount++] = c;
		numberLiterals(vm, c);
	}
	if (ownMaker(vm, copies)) {
		for (struct Class* c = copies; c; c = c->next) {
			struct Symbol* const s = symbolOf(vm, c->name, strlen(c->name));
			c->id = s->class->id;
			vm->classes[c->id] = c;
			s->class = c;
			numberLiterals(vm, c);
		}
		vm->ownMaker = true;
	}
	for (uint32_t i = FIRST_CLASS; i < vm->classCount; i++) {
		struct Class* const c = vm->classes[i];
		if (linkClass(vm, c)) {
			vm->methodCount += c->methodCount;
		}
	}
	if (!wellKnown(vm)) {
		return fail(vm, "the class library is incomplete");
	}
	for (uint32_t i = 0; i <= vm->classMask; i++) {
		vm->classes[i] = vm->classes[i] ? vm->classes[i] : vm->object;
	}
	vm->methods = vmAlloc(vm, (vm->methodCount + 1u) * sizeof(*vm->methods));
	vm->staticRefs = vmAlloc(vm, (vm->staticCount + 1u) * sizeof(*vm->staticRefs));
	vm->literalText = vmAlloc(vm, (vm->literalCount + 1u) * sizeof(*vm->literalText));
	if (!vm->methods || !vm->staticRefs || !vm->literalText) {
		return fail(vm, "out of memory");
	}
	uint32_t method = 0;
	for (uint32_t i = FIRST_CLASS; i < vm->classCount; i++) {
		struct Class* const c = vm->classes[i];
		if (!c->linked) {
			continue;
		}
		for (int n = 0; n < c->methodCount; n++) {
			struct Method* const m = &c->methods[n];
			m->id = method;
			vm->methods[method++] = m;
			if (m->flags & ACC_NATIVE) {
				m->native = c->library ? findNative(vm, m) : NULL;
				if (c->library && !m->native && vm->natives[2]) {   // (without a phone, its own have none)
					vmLog(vm, "the class library's %s.%s%s has no code", c->name, m->name, m->desc);
				}
			}
		}
		for (int n = 0; n < c->fieldCount; n++) {
			struct Field* const f = &c->fields[n];
			if ((f->flags & ACC_STATIC) && (f->desc[0] == 'L' || f->desc[0] == '[')) {
				vm->staticRefs[vm->staticRefCount++] = f;
			}
		}
	}
	for (uint32_t i = 0; i < vm->symbolRoom; i++) {
		if (vm->symbols[i].text && vm->symbols[i].literal >= 0) {
			vm->literalText[vm->symbols[i].literal] = vm->symbols[i].text;
		}
	}
	return true;
}
