/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// What a method's code has to be before it runs: whole instructions, jumps to the start of one, variables and
// constants that exist, and the same depth of stack however an instruction is reached. With that, an
// instruction can use the stack without checking it. The types on the stack aren't checked (see vm.h).

#include "internal.h"

#include <stdlib.h>

// What each instruction from nop to jsr_w takes off the stack and leaves on it. * for the ones worked out below.
static const char effects[] =
	"00" "010101010101" "0101" "0202" "010101" "0202" "0101" "010102"             // nop to ldc2_w
	"0102010201" "01010101" "02020202" "01010101" "02020202" "01010101"           // iload to aload_3
	"2122212221212121"                                                            // iaload to saload
	"1020102010" "10101010" "20202020" "10101010" "20202020" "10101010"           // istore to astore_3
	"3040304030303030"                                                            // iastore to sastore
	"10" "20" "12" "23" "34" "24" "35" "46" "22"                                  // pop to swap
	"21422142" "21422142" "21422142" "21422142" "21422142" "11221122"             // iadd to dneg
	"213221322132" "214221422142" "00"                                            // ishl to iinc
	"121112" "212122" "111212" "212221" "111111" "41" "2121" "4141"               // i2l to dcmpg
	"101010101010" "2020202020202020" "00" "01" "00" "10" "10"                    // ifeq to lookupswitch
	"102010201000" "********" "**********" "01" "11" "11" "11" "10" "11" "11" "1010" "**" "**" "1010" "00" "01";

// How long they are, 0 for the ones that vary
static const char lengths[] =
	"1111111111111111" "23233" "22222" "11111111111111111111" "11111111" "22222" "11111111111111111111" "11111111"
	"111111111" "111111111111111111111111" "111111111111" "3" "111111111111111" "11111" "3333333333333333" "2" "00"
	"111111" "3333" "33355" "32311331104" "3355";

static unsigned read16(const uint8_t* p) { return (unsigned) (p[0] << 8 | p[1]); }
static int32_t read32(const uint8_t* p) { return (int32_t) ((uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]); }

struct Check {
	const struct Method* m;
	uint16_t* depths;
	uint32_t* todo;
	uint32_t count;
	bool bad;
};

static void reach(struct Check* k, int64_t at, int depth) {
	if (at < 0 || at >= k->m->codeLength || depth < 0 || depth > k->m->maxStack) {
		k->bad = true;
	} else if (k->depths[at] == NO_DEPTH) {
		k->depths[at] = (uint16_t) depth;
		k->todo[k->count++] = (uint32_t) at;
	} else if (k->depths[at] != depth) {
		k->bad = true;
	}
}

static const struct Const* constant(const struct Class* c, unsigned index, int tag) {
	return index && index < c->constantCount && c->constants[index].tag == tag ? &c->constants[index] : NULL;
}

// A field's or a method's descriptor, by its constant
static const char* memberType(const struct Class* c, unsigned index, int tag) {
	const struct Const* const k = constant(c, index, tag);
	if (!k) {
		return NULL;
	}
	if (k->resolved) {
		return tag == 9 ? k->v.field->desc : k->v.method->desc;
	}
	const struct Const* const type = constant(c, k->b, 12);
	const struct Const* const name = type ? constant(c, type->a, 1) : NULL;
	const struct Const* const desc = type ? constant(c, type->b, 1) : NULL;
	const struct Const* const of = constant(c, k->a, 7);
	return name && desc && of && constant(c, of->a, 1) ? desc->v.s : NULL;
}

static int typeSlots(char letter) { return letter == 'V' ? 0 : letter == 'J' || letter == 'D' ? 2 : 1; }

static void checkAt(struct Check* k, uint32_t at) {
	const struct Method* const m = k->m;
	const struct Class* const c = m->owner;
	const uint8_t* const p = m->original + at;
	uint32_t const room = m->codeLength - at;
	int const op = *p;
	if (op > 201) {
		k->bad = true;
		return;
	}
	int64_t length = lengths[op] - '0';
	if (length > room) {
		k->bad = true;
		return;
	}
	int takes = effects[op * 2] - '0', leaves = effects[op * 2 + 1] - '0';
	int variable = -1;     // the last variable it uses
	bool goesOn = true;
	int const depth = k->depths[at];
	int64_t jumps[1];
	int jumpCount = 0;
	switch (op) {
	case 18:
		k->bad |= !constant(c, p[1], 3) && !constant(c, p[1], 4) && !constant(c, p[1], 7) && !constant(c, p[1], 8);
		break;
	case 19: {
		unsigned const n = read16(p + 1);
		k->bad |= !constant(c, n, 3) && !constant(c, n, 4) && !constant(c, n, 7) && !constant(c, n, 8);
		break;
	}
	case 20:
		k->bad |= !constant(c, read16(p + 1), 5) && !constant(c, read16(p + 1), 6);
		break;
	case 21: case 23: case 25: case 54: case 56: case 58: case 169: case 132:
		variable = p[1];
		goesOn = op != 169;
		break;
	case 22: case 24: case 55: case 57:
		variable = p[1] + 1;
		break;
	case 153: case 154: case 155: case 156: case 157: case 158: case 159: case 160: case 161: case 162: case 163:
	case 164: case 165: case 166: case 167: case 198: case 199:
		jumps[jumpCount++] = (int16_t) read16(p + 1);
		goesOn = op != 167;
		break;
	case 200:
		jumps[jumpCount++] = read32(p + 1);
		goesOn = false;
		break;
	case 168: case 201:
		// (What follows is reached when the subroutine returns, the address off the stack again)
		reach(k, at + (int64_t) (op == 168 ? (int16_t) read16(p + 1) : read32(p + 1)), depth + 1);
		leaves = 0;
		break;
	case 170: case 171: {
		uint32_t const pad = 3 - at % 4;
		uint32_t const start = 1 + pad;
		if (room < start + 8 || depth < 1 || (op == 170 && room < start + 12)) {
			k->bad = true;
			return;
		}
		int64_t entries, first, step;
		if (op == 170) {
			entries = (int64_t) read32(p + start + 8) - read32(p + start + 4) + 1;
			first = start + 12;
			step = 4;
		} else {
			entries = read32(p + start + 4);
			first = start + 8;
			step = 8;
		}
		if (entries < 0 || first + entries * step > room) {
			k->bad = true;
			return;
		}
		reach(k, at + (int64_t) read32(p + start), depth - 1);
		for (int64_t i = 0; i < entries; i++) {
			reach(k, at + (int64_t) read32(p + first + i * step + step - 4), depth - 1);
		}
		length = first + entries * step;
		goesOn = false;
		break;
	}
	case 172: case 173: case 174: case 175: case 176: case 177: {
		static const char letters[] = "IJFDLV";
		char const returns = m->returns == '[' ? 'L' : strchr("BCSZ", m->returns) ? 'I' : m->returns;
		k->bad |= letters[op - 172] != returns;
		goesOn = false;
		break;
	}
	case 191:
		goesOn = false;
		break;
	case 178: case 179: case 180: case 181: {
		const char* const type = memberType(c, read16(p + 1), 9);
		if (!type) {
			k->bad = true;
			return;
		}
		int const slots = typeSlots(type[0]);
		takes = (op >= 180) + (op & 1 ? slots : 0);
		leaves = op & 1 ? 0 : slots;
		break;
	}
	case 182: case 183: case 184: case 185: {
		const char* type = memberType(c, read16(p + 1), op == 185 ? 11 : 10);
		if (!type && op != 185) {
			type = memberType(c, read16(p + 1), 11);
		}
		if (!type || type[0] != '(') {
			k->bad = true;
			return;
		}
		takes = op != 184;
		for (type++; *type && *type != ')'; type++) {
			takes += typeSlots(*type);
			while (*type == '[') {
				type++;
			}
			type = *type == 'L' ? strchr(type, ';') : type;
			if (!type || !*type) {
				k->bad = true;
				return;
			}
		}
		k->bad |= !*type || takes > 255;
		leaves = *type ? typeSlots(type[1]) : 0;
		break;
	}
	case 186:
		k->bad = true;
		return;
	case 187: case 189: case 192: case 193:
		k->bad |= !constant(c, read16(p + 1), 7) || !constant(c, c->constants[read16(p + 1)].a, 1);
		break;
	case 188:
		k->bad |= p[1] < 4 || p[1] > 11;
		break;
	case 197:
		k->bad |= !constant(c, read16(p + 1), 7) || !constant(c, c->constants[read16(p + 1)].a, 1) || !p[3];
		takes = p[3];
		leaves = 1;
		break;
	case 196: {
		if (room < 4 || (p[1] == 132 && room < 6)) {
			k->bad = true;
			return;
		}
		int const wide = p[1];
		if (!((wide >= 21 && wide <= 25) || (wide >= 54 && wide <= 58) || wide == 132 || wide == 169)) {
			k->bad = true;
			return;
		}
		takes = effects[wide * 2] - '0';
		leaves = effects[wide * 2 + 1] - '0';
		variable = (int) read16(p + 2) + (wide == 22 || wide == 24 || wide == 55 || wide == 57);
		length = wide == 132 ? 6 : 4;
		goesOn = wide != 169;
		break;
	}
	default:
		// The ones with their variable in the instruction: four in a row for each type
		if ((op >= 26 && op <= 45) || (op >= 59 && op <= 78)) {
			int const n = op - (op <= 45 ? 26 : 59);
			variable = n % 4 + (n / 4 == 1 || n / 4 == 3);
		}
		break;
	}
	if (depth < takes || depth - takes + leaves > m->maxStack || variable >= m->maxLocals) {
		k->bad = true;
		return;
	}
	// No other instruction may start inside this one, or it inside another
	for (int64_t i = 1; i < length; i++) {
		if (k->depths[at + i] < NO_DEPTH - 1) {
			k->bad = true;
			return;
		}
		k->depths[at + i] = NO_DEPTH - 1;
	}
	for (int i = 0; i < jumpCount; i++) {
		reach(k, at + jumps[i], depth - takes + leaves);
	}
	if (goesOn) {
		reach(k, at + length, depth - takes + leaves);
	}
}

bool checkMethod(struct Vm* vm, struct Method* m) {
	if (m->checked) {
		return !m->bad;
	}
	m->checked = true;
	m->bad = true;
	if (!m->original || m->argSlots > m->maxLocals || m->maxStack + m->maxLocals > STACK_SLOTS / 2) {
		return false;
	}
	struct Check k = { .m = m, .depths = vmAlloc(vm, m->codeLength * sizeof(*k.depths)), .todo = malloc(m->codeLength * sizeof(*k.todo)) };
	m->code = vmAlloc(vm, m->codeLength);
	if (k.depths && k.todo && m->code) {
		memset(k.depths, 0xFF, m->codeLength * sizeof(*k.depths));
		reach(&k, 0, 0);
		// (Exception handlers are reached with the exception alone on the stack)
		for (int i = 0; i < m->handlerCount; i++) {
			const struct Handler* const h = &m->handlers[i];
			k.bad |= h->type && (!constant(m->owner, h->type, 7) || !constant(m->owner, m->owner->constants[h->type].a, 1));
			reach(&k, h->target, 1);
		}
		while (k.count && !k.bad) {
			checkAt(&k, k.todo[--k.count]);
		}
		for (uint32_t i = 0; i < m->codeLength; i++) {
			k.depths[i] = k.depths[i] == NO_DEPTH - 1 ? NO_DEPTH : k.depths[i];
		}
		memcpy(m->code, m->original, m->codeLength);
		m->depths = k.depths;
		m->bad = k.bad;
		m->plain = !k.bad && !(m->flags & (ACC_NATIVE | ACC_SYNCHRONIZED | ACC_ABSTRACT));
	}
	free(k.todo);
	if (m->bad) {
		vmLog(vm, "%s.%s%s has code that can't be right", m->owner->name, m->name, m->desc);
	}
	return !m->bad;
}
