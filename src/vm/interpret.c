/* Copyright (c) 2026 Magnominus
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

// The bytecodes. An instruction that names a class, field or method finds it the first time and is rewritten
// in place to one that doesn't have to look (the Q_ ones), so the code keeps its length and its addresses.
//
// Time is used by length: when the code goes somewhere else than on, the bytes since it last did are what it
// cost. A thread stops for another only then, at a jump backwards, a call or a return.

#include "internal.h"

#include <math.h>
#include <stdio.h>

enum {
	Q_FIRST = 203,
	Q_LDC = Q_FIRST, Q_LDC_W, Q_LDC_STRING, Q_LDC_W_STRING, Q_LDC2,
	Q_GETSTATIC, Q_GETSTATIC2, Q_PUTSTATIC, Q_PUTSTATIC2,
	Q_GETFIELD, Q_GETFIELD2, Q_PUTFIELD, Q_PUTFIELD2,
	Q_INVOKEVIRTUAL, Q_INVOKESPECIAL, Q_INVOKESTATIC, Q_INVOKEINTERFACE,
	Q_NEW, Q_CHECKCAST, Q_INSTANCEOF,
	Q_THIS_GETFIELD, Q_LOAD_LOAD,   // (two at once: the first's place in the code has it, and the second is there still)
	Q_END,
};

enum { CALL_COST = 8, NATIVE_COST = 12 };

static inline unsigned u16(const uint8_t* p) { return (unsigned) (p[0] << 8 | p[1]); }
static inline int32_t s32(const uint8_t* p) { return (int32_t) ((uint32_t) p[0] << 24 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 8 | p[3]); }
static inline unsigned own16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline void setOwn16(uint8_t* p, uint32_t v) { uint16_t const n = (uint16_t) v; memcpy(p, &n, 2); }

// --- What an instruction names. These give NULL or TYPE_NONE with the exception pending.

static uint32_t resolveType(struct Vm* vm, const struct Class* c, unsigned index) {
	struct Const* const k = &c->constants[index];
	if (!k->resolved) {
		const char* const name = c->constants[k->a].v.s;
		uint32_t const type = findType(vm, name, strlen(name));
		if (type == TYPE_NONE) {
			throwNew(vm, "java/lang/NoClassDefFoundError", "%s", name);
			return TYPE_NONE;
		}
		k->v.type = type;
		k->resolved = true;
	}
	return k->v.type;
}

static struct Class* memberOwner(struct Vm* vm, const struct Class* c, const struct Const* k) {
	uint32_t const type = resolveType(vm, c, k->a);
	return type == TYPE_NONE ? NULL : classOfType(vm, type);
}

static struct Field* resolveField(struct Vm* vm, const struct Class* c, unsigned index, bool isStatic) {
	struct Const* const k = &c->constants[index];
	if (!k->resolved) {
		const struct Class* const of = memberOwner(vm, c, k);
		if (!of) {
			return NULL;
		}
		const struct Const* const type = &c->constants[k->b];
		const char* const name = c->constants[type->a].v.s;
		struct Field* const f = findField(of, name, c->constants[type->b].v.s);
		if (!f) {
			throwNew(vm, "java/lang/NoSuchFieldError", "%s.%s", of->name, name);
			return NULL;
		}
		k->v.field = f;
		k->at = f->at;
		k->resolved = true;
	}
	if (!(k->v.field->flags & ACC_STATIC) == isStatic) {
		throwNew(vm, "java/lang/IncompatibleClassChangeError", "%s.%s", k->v.field->owner->name, k->v.field->name);
		return NULL;
	}
	return k->v.field;
}

static struct Method* resolveMethod(struct Vm* vm, const struct Class* c, unsigned index, bool isStatic) {
	struct Const* const k = &c->constants[index];
	if (!k->resolved) {
		const struct Class* const of = memberOwner(vm, c, k);
		if (!of) {
			return NULL;
		}
		const struct Const* const type = &c->constants[k->b];
		const char* const name = c->constants[type->a].v.s;
		const char* const desc = c->constants[type->b].v.s;
		struct Method* m = findMethod(of, name, desc);
		m = m || !(of->flags & ACC_INTERFACE) ? m : findMethod(vm->object, name, desc);
		if (!m) {
			throwNew(vm, "java/lang/NoSuchMethodError", "%s.%s%s", of->name, name, desc);
			return NULL;
		}
		if (!(m->flags & ACC_STATIC) == isStatic && strlen(name) < 64) {
			// (Some of the library's are called with an object by one game and without by another: it has both, which
			// Java can't by one name)
			char other[80];
			snprintf(other, sizeof(other), "%s$other", name);
			struct Method* const o = findMethodText(vm, of, other, desc);
			m = o && !(o->flags & ACC_STATIC) != isStatic ? o : m;
		}
		k->v.method = m;
		k->resolved = true;
	}
	if (!(k->v.method->flags & ACC_STATIC) == isStatic) {
		throwNew(vm, "java/lang/IncompatibleClassChangeError", "%s.%s", k->v.method->owner->name, k->v.method->name);
		return NULL;
	}
	return k->v.method;
}

// The method a call on an object of this type reaches, by its name; NULL for none
static struct Method* findInterface(struct Vm* vm, uint32_t type, const struct Method* wanted) {
	uint32_t const slot = (type * 31 + wanted->id * 7) % (sizeof(vm->interfaceCache) / sizeof(*vm->interfaceCache));
	if (vm->interfaceCache[slot].wanted == wanted && vm->interfaceCache[slot].type == type) {
		return vm->interfaceCache[slot].found;
	}
	const struct Class* const c = classOfType(vm, type);
	struct Method* found = NULL;
	for (uint32_t i = 0; i < c->tableCount && !(found && found->flags & ACC_PUBLIC); i++) {   // (see hidden() in load.c)
		if (c->table[i]->name == wanted->name && c->table[i]->desc == wanted->desc && (!found || c->table[i]->flags & ACC_PUBLIC)) {
			found = c->table[i];
		}
	}
	if (found) {
		vm->interfaceCache[slot].type = type;
		vm->interfaceCache[slot].wanted = wanted;
		vm->interfaceCache[slot].found = found;
	}
	return found;
}

// --- Classes' initializers

static void classDone(struct Vm* vm, uint32_t id, enum ClassState state) {
	vm->classStates[id] = (uint8_t) state;
	for (int i = 0; i < VM_THREADS; i++) {
		struct Thread* const t = &vm->s->threads[i];
		if (t->state == THREAD_PARKED && t->on == 0 && !t->wakeAt) {
			wakeThread(vm, t);
		}
	}
}

// A step toward the class being ready: INIT_PUSHED when an initializer has to run first, and the caller tries again
enum InitDone initClass(struct Vm* vm, struct Class* c) {
	for (;;) {
		struct Class* first = c;
		// Its superclasses first, the furthest up that isn't ready
		if (!(c->flags & ACC_INTERFACE) && vm->classStates[c->id] == CLASS_NEW) {
			for (struct Class* k = c->super; k; k = k->super) {
				if (vm->classStates[k->id] != CLASS_READY &&
					!(vm->classStates[k->id] == CLASS_RUNNING && vm->classOwners[k->id] == vm->s->current)) {
					first = k;
				}
			}
		}
		switch (vm->classStates[first->id]) {
		case CLASS_READY:
			return INIT_READY;
		case CLASS_FAILED:
			throwNew(vm, "java/lang/NoClassDefFoundError", "%s", first->name);
			return INIT_THROW;
		case CLASS_RUNNING:
			if (vm->classOwners[first->id] == vm->s->current) {
				return INIT_READY;
			}
			currentThread(vm)->state = THREAD_PARKED;
			currentThread(vm)->on = 0;
			currentThread(vm)->wakeAt = 0;
			return INIT_WAIT;
		default:
			break;
		}
		for (int i = 0; i < first->fieldCount; i++) {
			const struct Field* const f = &first->fields[i];
			if (!(f->flags & ACC_STATIC) || !f->constant || f->constant >= first->constantCount) {
				continue;
			}
			const struct Const* const k = &first->constants[f->constant];
			if (k->tag == 3 || k->tag == 4) {
				vm->statics[f->at] = k->v.i;
			} else if (k->tag == 5 || k->tag == 6) {
				if (f->desc[0] == 'J' || f->desc[0] == 'D') {
					setSlot64(&vm->statics[f->at], k->v.l);
				}
			} else if (k->tag == 8) {
				Ref const text = literal(vm, k->v.literal);
				if (!text) {
					return INIT_THROW;
				}
				vm->statics[f->at] = (int32_t) text;
			}
		}
		if (first->initializer) {
			struct Thread* const t = currentThread(vm);
			if (!checkMethod(vm, first->initializer)) {
				vm->classStates[first->id] = CLASS_FAILED;
				throwNew(vm, "java/lang/VerifyError", "%s", first->name);
				return INIT_THROW;
			}
			if (!pushFrame(vm, t, first->initializer, 0)) {
				return INIT_THROW;
			}
			stackOf(vm, vm->s->current)[t->frame + FRAME_CLASS] = (int32_t) first->id;
			vm->classStates[first->id] = CLASS_RUNNING;
			vm->classOwners[first->id] = (uint8_t) vm->s->current;
			return INIT_PUSHED;
		}
		vm->classStates[first->id] = CLASS_READY;
		if (first == c) {
			return INIT_READY;
		}
	}
}

// --- Exceptions

// Takes the top frame off, with what it held; the thread's state is as the caller of it left it
static void popFrame(struct Vm* vm, struct Thread* t, bool failed) {
	const int32_t* const stack = stackOf(vm, vm->s->current);
	const int32_t* const f = stack + t->frame;
	if (f[FRAME_LOCK]) {
		unlockObject(vm, (Ref) f[FRAME_LOCK]);
	}
	if (f[FRAME_CLASS]) {
		classDone(vm, (uint32_t) f[FRAME_CLASS], failed ? CLASS_FAILED : CLASS_READY);
	}
	t->sp = t->frame - vm->methods[f[FRAME_METHOD]]->maxLocals;
	t->frame = f[FRAME_PREVIOUS];
}

static void uncaught(struct Vm* vm, const char* line) { vmLog(vm, "%s", line); }

// Goes to the handler of the pending exception; false when the thread has none, and it's over
static bool unwind(struct Vm* vm) {
	struct Thread* const t = currentThread(vm);
	int32_t* const stack = stackOf(vm, vm->s->current);
	Ref const thrown = vm->s->pending;
	const struct Class* const type = classOfType(vm, typeOf(vm, thrown));
	bool here = true;   // the frame's address is the instruction's that threw, not the one's after it
	vm->s->pending = 0;
	while (t->frame >= 0) {
		int32_t* const f = stack + t->frame;
		const struct Method* const m = vm->methods[f[FRAME_METHOD]];
		int32_t const pc = f[FRAME_PC] - !here;
		for (int i = 0; i < m->handlerCount; i++) {
			struct Handler* const h = &m->handlers[i];
			if (pc < h->start || pc >= h->end) {
				continue;
			}
			if (h->type) {
				if (!h->class) {
					h->class = findClass(vm, m->owner->constants[m->owner->constants[h->type].a].v.s);
				}
				const struct Class* const c = h->class;
				if (!c || c->broken || !isSubclass(type, c)) {
					continue;
				}
			}
			f[FRAME_PC] = h->target;
			f[FRAME_SLOTS] = (int32_t) thrown;
			t->sp = t->frame + FRAME_SLOTS + 1;
			return true;
		}
		here = f[FRAME_CLASS] != 0;
		popFrame(vm, t, true);
	}
	vmLog(vm, "a thread ended with an exception:");
	describeThrowable(vm, thrown, uncaught);
	endThread(vm, t);
	return false;
}

// --- The interpreter

static int32_t toInt(double v) { return v != v ? 0 : v >= 2147483647.0 ? INT32_MAX : v <= -2147483648.0 ? INT32_MIN : (int32_t) v; }
static int64_t toLong(double v) { return v != v ? 0 : v >= 9223372036854775807.0 ? INT64_MAX : v <= -9223372036854775808.0 ? INT64_MIN : (int64_t) v; }

void interpret(struct Vm* vm) {
	struct VmState* const s = vm->s;
	struct Thread* const t = currentThread(vm);
	int32_t* const stack = stackOf(vm, s->current);
	uint8_t* const heap = vm->heap;
	uint32_t const mask = vm->mask;
	const uint8_t* pc;
	const uint8_t* since;       // where the code last came to: what's between isn't paid for yet
	uint8_t* code;
	int32_t* sp;
	int32_t* locals;
	int32_t* frame;
	struct Const* constants;
	const struct Class* owner;
	int32_t left;
	struct Method* method;
	int32_t wrong = 0;          // an index past its array's end

	#define SAVE() (frame[FRAME_PC] = (int32_t) (pc - code), t->sp = (int32_t) (sp - stack), s->left = left)
	#define LOAD() do { \
		frame = stack + t->frame; \
		method = vm->methods[frame[FRAME_METHOD]]; \
		code = method->code; \
		owner = method->owner; \
		constants = owner->constants; \
		pc = since = code + frame[FRAME_PC]; \
		sp = stack + t->sp; \
		locals = frame - method->maxLocals; \
		left = s->left; \
	} while (0)
	#define PAY() (left -= (int32_t) (pc - since), since = pc)
	#define THROW(...) do { PAY(); SAVE(); throwNew(vm, __VA_ARGS__); goto thrown; } while (0)
	#define NULL_CHECK(ref) do { if (!(ref)) goto nullPointer; } while (0)
	#define AT(at) (heap + ((at) & mask))
	#define JUMP(offset) do { \
		int32_t const by = (offset); \
		left -= (int32_t) (pc - since) + 3; \
		pc += by; \
		since = pc; \
		if (by <= 0 && left <= 0) goto stop; \
		NEXT; \
	} while (0)
	#define NEXT goto *labels[*pc]
	#define ON(n) do { pc += (n); NEXT; } while (0)

	static const void* const labels[256] = {
		[0] = &&op_nop, &&op_aconst_null, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst, &&op_iconst,
		&&op_lconst, &&op_lconst, &&op_fconst, &&op_fconst, &&op_fconst, &&op_dconst, &&op_dconst, &&op_bipush, &&op_sipush,
		&&op_ldc, &&op_ldc_w, &&op_ldc2_w,
		[21] = &&op_iload, &&op_load2, &&op_load, &&op_load2, &&op_load,
		[26] = &&op_load_0, &&op_load_1, &&op_load_2, &&op_load_3, &&op_load2_0, &&op_load2_1, &&op_load2_2, &&op_load2_3,
		&&op_load_0, &&op_load_1, &&op_load_2, &&op_load_3, &&op_load2_0, &&op_load2_1, &&op_load2_2, &&op_load2_3,
		[43] = &&op_load_1, &&op_load_2, &&op_load_3,
		[42] = &&op_aload_0,
		[46] = &&op_iaload, &&op_laload, &&op_iaload, &&op_laload, &&op_iaload, &&op_baload, &&op_caload, &&op_saload,
		[54] = &&op_store, &&op_store2, &&op_store, &&op_store2, &&op_store,
		[59] = &&op_store_0, &&op_store_1, &&op_store_2, &&op_store_3, &&op_store2_0, &&op_store2_1, &&op_store2_2, &&op_store2_3,
		&&op_store_0, &&op_store_1, &&op_store_2, &&op_store_3, &&op_store2_0, &&op_store2_1, &&op_store2_2, &&op_store2_3,
		&&op_store_0, &&op_store_1, &&op_store_2, &&op_store_3,
		[79] = &&op_iastore, &&op_lastore, &&op_iastore, &&op_lastore, &&op_aastore, &&op_bastore, &&op_castore, &&op_castore,
		[87] = &&op_pop, &&op_pop2, &&op_dup, &&op_dup_x1, &&op_dup_x2, &&op_dup2, &&op_dup2_x1, &&op_dup2_x2, &&op_swap,
		[96] = &&op_iadd, &&op_ladd, &&op_fadd, &&op_dadd, &&op_isub, &&op_lsub, &&op_fsub, &&op_dsub,
		&&op_imul, &&op_lmul, &&op_fmul, &&op_dmul, &&op_idiv, &&op_ldiv, &&op_fdiv, &&op_ddiv,
		&&op_irem, &&op_lrem, &&op_frem, &&op_drem, &&op_ineg, &&op_lneg, &&op_fneg, &&op_dneg,
		[120] = &&op_ishl, &&op_lshl, &&op_ishr, &&op_lshr, &&op_iushr, &&op_lushr, &&op_iand, &&op_land, &&op_ior, &&op_lor, &&op_ixor, &&op_lxor,
		[132] = &&op_iinc, &&op_i2l, &&op_i2f, &&op_i2d, &&op_l2i, &&op_l2f, &&op_l2d, &&op_f2i, &&op_f2l, &&op_f2d, &&op_d2i, &&op_d2l, &&op_d2f,
		&&op_i2b, &&op_i2c, &&op_i2s, &&op_lcmp, &&op_fcmpl, &&op_fcmpg, &&op_dcmpl, &&op_dcmpg,
		[153] = &&op_ifeq, &&op_ifne, &&op_iflt, &&op_ifge, &&op_ifgt, &&op_ifle,
		&&op_if_icmpeq, &&op_if_icmpne, &&op_if_icmplt, &&op_if_icmpge, &&op_if_icmpgt, &&op_if_icmple, &&op_if_icmpeq, &&op_if_icmpne,
		[167] = &&op_goto, &&op_jsr, &&op_ret, &&op_tableswitch, &&op_lookupswitch,
		[172] = &&op_return1, &&op_return2, &&op_return1, &&op_return2, &&op_return1, &&op_return0,
		[178] = &&op_getstatic, &&op_putstatic, &&op_getfield, &&op_putfield, &&op_invokevirtual, &&op_invokespecial, &&op_invokestatic, &&op_invokeinterface,
		[186] = &&op_bad, &&op_new, &&op_newarray, &&op_anewarray, &&op_arraylength, &&op_athrow, &&op_checkcast, &&op_instanceof,
		&&op_monitorenter, &&op_monitorexit, &&op_wide, &&op_multianewarray, &&op_ifeq, &&op_ifne, &&op_goto_w, &&op_jsr_w,
		[202] = &&op_bad,
		[Q_LDC] = &&q_ldc, &&q_ldc_w, &&q_ldc_string, &&q_ldc_w_string, &&q_ldc2,
		&&q_getstatic, &&q_getstatic2, &&q_putstatic, &&q_putstatic2, &&q_getfield, &&q_getfield2, &&q_putfield, &&q_putfield2,
		&&q_invokevirtual, &&q_invokespecial, &&q_invokestatic, &&q_invokeinterface, &&q_new, &&q_checkcast, &&q_instanceof, &&q_this_getfield, &&q_load_load,
		[Q_END ... 255] = &&op_bad,
	};

	if (t->thrown) {
		s->pending = t->thrown;
		t->thrown = 0;
		if (!unwind(vm)) {
			return;
		}
	} else if (t->interrupted && t->wasInterrupted) {
		// interrupt() ended a sleep or a wait
		t->interrupted = t->wasInterrupted = 0;
		throwNew(vm, "java/lang/InterruptedException", NULL);
		stack[t->frame + FRAME_PC]--;   // (the call that waited, for its handlers; any byte of it does)
		if (!unwind(vm)) {
			return;
		}
	}
	LOAD();
	NEXT;

op_nop: ON(1);
op_aconst_null: *sp++ = 0; ON(1);
op_iconst: *sp++ = *pc - 3; ON(1);
op_lconst: setSlot64(sp, *pc - 9); sp += 2; ON(1);
op_fconst: *sp++ = floatSlot((float) (*pc - 11)); ON(1);
op_dconst: setSlotDouble(sp, *pc - 14); sp += 2; ON(1);
op_bipush: *sp++ = (int8_t) pc[1]; ON(2);
op_sipush: *sp++ = (int16_t) u16(pc + 1); ON(3);

op_ldc: {
	const struct Const* const k = &constants[pc[1]];
	if (k->tag == 7) {
		goto loadClass;
	}
	code[pc - code] = k->tag == 8 ? Q_LDC_STRING : Q_LDC;
	NEXT;
}
op_ldc_w: {
	const struct Const* const k = &constants[u16(pc + 1)];
	if (k->tag == 7) {
		goto loadClass;
	}
	code[pc - code] = k->tag == 8 ? Q_LDC_W_STRING : Q_LDC_W;
	NEXT;
}
loadClass: {
	PAY();
	SAVE();
	uint32_t const type = resolveType(vm, owner, *pc == 18 ? pc[1] : u16(pc + 1));
	Ref const mirror = type == TYPE_NONE ? 0 : mirrorOf(vm, type);
	if (!mirror) {
		goto thrown;
	}
	left = s->left;
	*sp++ = (int32_t) mirror;
	ON(*pc == 18 ? 2 : 3);
}
op_ldc2_w: code[pc - code] = Q_LDC2; NEXT;
q_ldc: *sp++ = constants[pc[1]].v.i; ON(2);
q_ldc_w: *sp++ = constants[u16(pc + 1)].v.i; ON(3);
q_ldc2: setSlot64(sp, constants[u16(pc + 1)].v.l); sp += 2; ON(3);
q_ldc_string: q_ldc_w_string: {
	int const wide = *pc == Q_LDC_W_STRING;
	uint32_t const n = constants[wide ? u16(pc + 1) : pc[1]].v.literal;
	Ref text = vm->literals[n];
	if (!text) {
		PAY();
		SAVE();
		text = literal(vm, n);
		if (!text) {
			goto thrown;
		}
		left = s->left;
	}
	*sp++ = (int32_t) text;
	ON(2 + wide);
}

op_load: *sp++ = locals[pc[1]]; ON(2);
op_load2: { int64_t const v = slot64(&locals[pc[1]]); setSlot64(sp, v); sp += 2; ON(2); }
op_load_0: *sp++ = locals[0]; ON(1);
op_iload: {
	*sp++ = locals[pc[1]];
	if (pc[2] == 21) {
		code[pc - code] = Q_LOAD_LOAD;
	}
	ON(2);
}
op_aload_0: {
	*sp++ = locals[0];
	if (pc[1] == Q_GETFIELD) {
		code[pc - code] = Q_THIS_GETFIELD;
	}
	ON(1);
}
q_load_load: sp[0] = locals[pc[1]]; sp[1] = locals[pc[3]]; sp += 2; ON(4);
q_this_getfield: {
	uint32_t const ref = (uint32_t) locals[0];
	if (!ref) {
		*sp++ = 0;
		ON(1);   // (getfield throws)
	}
	memcpy(sp++, AT(ref + own16(pc + 2)), 4);
	ON(4);
}
op_load_1: *sp++ = locals[1]; ON(1);
op_load_2: *sp++ = locals[2]; ON(1);
op_load_3: *sp++ = locals[3]; ON(1);
op_load2_0: setSlot64(sp, slot64(&locals[0])); sp += 2; ON(1);
op_load2_1: setSlot64(sp, slot64(&locals[1])); sp += 2; ON(1);
op_load2_2: setSlot64(sp, slot64(&locals[2])); sp += 2; ON(1);
op_load2_3: setSlot64(sp, slot64(&locals[3])); sp += 2; ON(1);
op_store: locals[pc[1]] = *--sp; ON(2);
op_store2: sp -= 2; setSlot64(&locals[pc[1]], slot64(sp)); ON(2);
op_store_0: locals[0] = *--sp; ON(1);
op_store_1: locals[1] = *--sp; ON(1);
op_store_2: locals[2] = *--sp; ON(1);
op_store_3: locals[3] = *--sp; ON(1);
op_store2_0: sp -= 2; setSlot64(&locals[0], slot64(sp)); ON(1);
op_store2_1: sp -= 2; setSlot64(&locals[1], slot64(sp)); ON(1);
op_store2_2: sp -= 2; setSlot64(&locals[2], slot64(sp)); ON(1);
op_store2_3: sp -= 2; setSlot64(&locals[3], slot64(sp)); ON(1);

	// An element, its array and number checked: ref and index are set, and at is where it is
	#define ELEMENT(shift, refAt, indexAt) \
		uint32_t const ref = (uint32_t) (refAt), index = (uint32_t) (indexAt); \
		NULL_CHECK(ref); \
		uint32_t length; \
		memcpy(&length, AT(ref + 8), 4); \
		if (index >= length) { wrong = (int32_t) index; goto badIndex; } \
		uint8_t* const at = AT(ref + ARRAY_HEADER + (index << (shift)))
op_iaload: { ELEMENT(2, sp[-2], sp[-1]); memcpy(&sp[-2], at, 4); sp--; ON(1); }
op_laload: { ELEMENT(3, sp[-2], sp[-1]); memcpy(&sp[-2], at, 8); ON(1); }
op_baload: { ELEMENT(0, sp[-2], sp[-1]); sp[-2] = (int8_t) *at; sp--; ON(1); }
op_caload: { ELEMENT(1, sp[-2], sp[-1]); uint16_t v; memcpy(&v, at, 2); sp[-2] = v; sp--; ON(1); }
op_saload: { ELEMENT(1, sp[-2], sp[-1]); int16_t v; memcpy(&v, at, 2); sp[-2] = v; sp--; ON(1); }
op_iastore: { ELEMENT(2, sp[-3], sp[-2]); memcpy(at, &sp[-1], 4); sp -= 3; ON(1); }
op_lastore: { ELEMENT(3, sp[-4], sp[-3]); memcpy(at, &sp[-2], 8); sp -= 4; ON(1); }
op_bastore: {
	ELEMENT(0, sp[-3], sp[-2]);
	uint32_t type;
	memcpy(&type, AT(ref), 4);
	*at = (uint8_t) (type == TYPE(T_BOOLEAN, 1) ? sp[-1] & 1 : sp[-1]);
	sp -= 3;
	ON(1);
}
op_castore: { ELEMENT(1, sp[-3], sp[-2]); uint16_t const v = (uint16_t) sp[-1]; memcpy(at, &v, 2); sp -= 3; ON(1); }
op_aastore: {
	ELEMENT(2, sp[-3], sp[-2]);
	uint32_t const value = (uint32_t) sp[-1];
	if (value) {
		uint32_t type, has;
		memcpy(&type, AT(ref), 4);
		memcpy(&has, AT(value), 4);
		if (type != has + TYPE(0, 1) && !isAssignable(vm, has, type - TYPE(0, 1))) {
			char name[256];
			typeName(vm, has, name, sizeof(name));
			THROW("java/lang/ArrayStoreException", "%s", name);
		}
	}
	memcpy(at, &value, 4);
	sp -= 3;
	ON(1);
}

op_pop: sp--; ON(1);
op_pop2: sp -= 2; ON(1);
op_dup: sp[0] = sp[-1]; sp++; ON(1);
op_dup_x1: { int32_t const a = sp[-1], b = sp[-2]; sp[-2] = a; sp[-1] = b; *sp++ = a; ON(1); }
op_dup_x2: { int32_t const a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = a; sp[-2] = c; sp[-1] = b; *sp++ = a; ON(1); }
op_dup2: { int32_t const a = sp[-1], b = sp[-2]; sp[0] = b; sp[1] = a; sp += 2; ON(1); }
op_dup2_x1: { int32_t const a = sp[-1], b = sp[-2], c = sp[-3]; sp[-3] = b; sp[-2] = a; sp[-1] = c; sp[0] = b; sp[1] = a; sp += 2; ON(1); }
op_dup2_x2: {
	int32_t const a = sp[-1], b = sp[-2], c = sp[-3], d = sp[-4];
	sp[-4] = b; sp[-3] = a; sp[-2] = d; sp[-1] = c; sp[0] = b; sp[1] = a;
	sp += 2;
	ON(1);
}
op_swap: { int32_t const a = sp[-1]; sp[-1] = sp[-2]; sp[-2] = a; ON(1); }

	#define INT2(result) do { uint32_t const a = (uint32_t) sp[-2], b = (uint32_t) sp[-1]; sp--; sp[-1] = (int32_t) (result); ON(1); } while (0)
	#define LONG2(result) do { uint64_t const a = (uint64_t) slot64(sp - 4), b = (uint64_t) slot64(sp - 2); sp -= 2; setSlot64(sp - 2, (int64_t) (result)); ON(1); } while (0)
	#define FLOAT2(result) do { float const a = slotFloat(sp[-2]), b = slotFloat(sp[-1]); sp--; sp[-1] = floatSlot(result); ON(1); } while (0)
	#define DOUBLE2(result) do { double const a = slotDouble(sp - 4), b = slotDouble(sp - 2); sp -= 2; setSlotDouble(sp - 2, result); ON(1); } while (0)
op_iadd: INT2(a + b);
op_isub: INT2(a - b);
op_imul: INT2(a * b);
op_iand: INT2(a & b);
op_ior: INT2(a | b);
op_ixor: INT2(a ^ b);
op_ishl: INT2(a << (b & 31));
op_ishr: INT2((int32_t) a >> (b & 31));
op_iushr: INT2(a >> (b & 31));
op_ladd: LONG2(a + b);
op_lsub: LONG2(a - b);
op_lmul: LONG2(a * b);
op_land: LONG2(a & b);
op_lor: LONG2(a | b);
op_lxor: LONG2(a ^ b);
op_fadd: FLOAT2(a + b);
op_fsub: FLOAT2(a - b);
op_fmul: FLOAT2(a * b);
op_fdiv: FLOAT2(a / b);
op_frem: FLOAT2(fmodf(a, b));
op_dadd: DOUBLE2(a + b);
op_dsub: DOUBLE2(a - b);
op_dmul: DOUBLE2(a * b);
op_ddiv: DOUBLE2(a / b);
op_drem: DOUBLE2(fmod(a, b));
op_idiv: {
	int32_t const a = sp[-2], b = sp[-1];
	if (!b) {
		goto divideByZero;
	}
	sp--;
	sp[-1] = b == -1 ? (int32_t) (0u - (uint32_t) a) : a / b;
	ON(1);
}
op_irem: {
	int32_t const a = sp[-2], b = sp[-1];
	if (!b) {
		goto divideByZero;
	}
	sp--;
	sp[-1] = b == -1 ? 0 : a % b;
	ON(1);
}
op_ldiv: {
	int64_t const a = slot64(sp - 4), b = slot64(sp - 2);
	if (!b) {
		goto divideByZero;
	}
	sp -= 2;
	setSlot64(sp - 2, b == -1 ? (int64_t) (0u - (uint64_t) a) : a / b);
	ON(1);
}
op_lrem: {
	int64_t const a = slot64(sp - 4), b = slot64(sp - 2);
	if (!b) {
		goto divideByZero;
	}
	sp -= 2;
	setSlot64(sp - 2, b == -1 ? 0 : a % b);
	ON(1);
}
op_ineg: sp[-1] = (int32_t) (0u - (uint32_t) sp[-1]); ON(1);
op_lneg: setSlot64(sp - 2, (int64_t) (0u - (uint64_t) slot64(sp - 2))); ON(1);
op_fneg: sp[-1] = floatSlot(-slotFloat(sp[-1])); ON(1);
op_dneg: setSlotDouble(sp - 2, -slotDouble(sp - 2)); ON(1);
op_lshl: { int const by = sp[-1] & 63; sp--; setSlot64(sp - 2, (int64_t) ((uint64_t) slot64(sp - 2) << by)); ON(1); }
op_lshr: { int const by = sp[-1] & 63; sp--; setSlot64(sp - 2, slot64(sp - 2) >> by); ON(1); }
op_lushr: { int const by = sp[-1] & 63; sp--; setSlot64(sp - 2, (int64_t) ((uint64_t) slot64(sp - 2) >> by)); ON(1); }
op_iinc: locals[pc[1]] = (int32_t) ((uint32_t) locals[pc[1]] + (uint32_t) (int8_t) pc[2]); ON(3);

op_i2l: setSlot64(sp - 1, sp[-1]); sp++; ON(1);
op_i2f: sp[-1] = floatSlot((float) sp[-1]); ON(1);
op_i2d: setSlotDouble(sp - 1, sp[-1]); sp++; ON(1);
op_l2i: sp--; sp[-1] = (int32_t) slot64(sp - 1); ON(1);
op_l2f: sp--; sp[-1] = floatSlot((float) slot64(sp - 1)); ON(1);
op_l2d: setSlotDouble(sp - 2, (double) slot64(sp - 2)); ON(1);
op_f2i: sp[-1] = toInt(slotFloat(sp[-1])); ON(1);
op_f2l: setSlot64(sp - 1, toLong(slotFloat(sp[-1]))); sp++; ON(1);
op_f2d: setSlotDouble(sp - 1, slotFloat(sp[-1])); sp++; ON(1);
op_d2i: sp--; sp[-1] = toInt(slotDouble(sp - 1)); ON(1);
op_d2l: setSlot64(sp - 2, toLong(slotDouble(sp - 2))); ON(1);
op_d2f: sp--; sp[-1] = floatSlot((float) slotDouble(sp - 1)); ON(1);
op_i2b: sp[-1] = (int8_t) sp[-1]; ON(1);
op_i2c: sp[-1] = (uint16_t) sp[-1]; ON(1);
op_i2s: sp[-1] = (int16_t) sp[-1]; ON(1);

op_lcmp: { int64_t const a = slot64(sp - 4), b = slot64(sp - 2); sp -= 3; sp[-1] = (a > b) - (a < b); ON(1); }
op_fcmpl: { float const a = slotFloat(sp[-2]), b = slotFloat(sp[-1]); sp--; sp[-1] = a > b ? 1 : a == b ? 0 : -1; ON(1); }
op_fcmpg: { float const a = slotFloat(sp[-2]), b = slotFloat(sp[-1]); sp--; sp[-1] = a < b ? -1 : a == b ? 0 : 1; ON(1); }
op_dcmpl: { double const a = slotDouble(sp - 4), b = slotDouble(sp - 2); sp -= 3; sp[-1] = a > b ? 1 : a == b ? 0 : -1; ON(1); }
op_dcmpg: { double const a = slotDouble(sp - 4), b = slotDouble(sp - 2); sp -= 3; sp[-1] = a < b ? -1 : a == b ? 0 : 1; ON(1); }

	#define IF(condition) do { if (condition) JUMP((int16_t) u16(pc + 1)); ON(3); } while (0)
op_ifeq: sp--; IF(sp[0] == 0);
op_ifne: sp--; IF(sp[0] != 0);
op_iflt: sp--; IF(sp[0] < 0);
op_ifge: sp--; IF(sp[0] >= 0);
op_ifgt: sp--; IF(sp[0] > 0);
op_ifle: sp--; IF(sp[0] <= 0);
op_if_icmpeq: sp -= 2; IF(sp[0] == sp[1]);
op_if_icmpne: sp -= 2; IF(sp[0] != sp[1]);
op_if_icmplt: sp -= 2; IF(sp[0] < sp[1]);
op_if_icmpge: sp -= 2; IF(sp[0] >= sp[1]);
op_if_icmpgt: sp -= 2; IF(sp[0] > sp[1]);
op_if_icmple: sp -= 2; IF(sp[0] <= sp[1]);
op_goto: JUMP((int16_t) u16(pc + 1));
op_goto_w: JUMP(s32(pc + 1));
op_jsr: *sp++ = (int32_t) (pc - code) + 3; JUMP((int16_t) u16(pc + 1));
op_jsr_w: *sp++ = (int32_t) (pc - code) + 5; JUMP(s32(pc + 1));
	// (Only to where a jsr leaves the stack as it is here)
	#define RETURN_TO(n) do { \
		uint32_t const to = (uint32_t) locals[n]; \
		if (to >= method->codeLength || method->depths[to] != sp - frame - FRAME_SLOTS) goto op_bad; \
		JUMP((int32_t) (code + to - pc)); \
	} while (0)
op_ret: RETURN_TO(pc[1]);
op_tableswitch: {
	const uint8_t* const p = code + ((pc - code + 4) & ~3);
	uint32_t const n = (uint32_t) *--sp - (uint32_t) s32(p + 4);
	JUMP(n <= (uint32_t) s32(p + 8) - (uint32_t) s32(p + 4) ? s32(p + 12 + n * 4) : s32(p));
}
op_lookupswitch: {
	const uint8_t* const p = code + ((pc - code + 4) & ~3);
	int32_t const key = *--sp;
	int32_t low = 0, high = s32(p + 4) - 1;
	while (low <= high) {
		int32_t const middle = (low + high) / 2, has = s32(p + 8 + middle * 8);
		if (has == key) {
			JUMP(s32(p + 12 + middle * 8));
		}
		if (has < key) {
			low = middle + 1;
		} else {
			high = middle - 1;
		}
	}
	JUMP(s32(p));
}
op_wide: {
	unsigned const n = u16(pc + 2);
	switch (pc[1]) {
	case 21: case 23: case 25: *sp++ = locals[n]; ON(4);
	case 22: case 24: setSlot64(sp, slot64(&locals[n])); sp += 2; ON(4);
	case 54: case 56: case 58: locals[n] = *--sp; ON(4);
	case 55: case 57: sp -= 2; setSlot64(&locals[n], slot64(sp)); ON(4);
	case 132: locals[n] = (int32_t) ((uint32_t) locals[n] + (uint32_t) (int16_t) u16(pc + 4)); ON(6);
	case 169: RETURN_TO(n);
	default: goto op_bad;
	}
}

	// The class a static member or a new object is of: ready, or its initializer runs and this is tried again
	#define READY(class) do { \
		if (vm->classStates[(class)->id] != CLASS_READY) { \
			enum InitDone const done = initClass(vm, (class)); \
			if (done == INIT_THROW) goto thrown; \
			if (done == INIT_WAIT) return; \
			if (done == INIT_PUSHED) { LOAD(); NEXT; } \
			left = s->left; \
		} \
	} while (0)
op_getstatic: op_putstatic: {
	bool const put = *pc == 179;
	PAY();
	SAVE();
	const struct Field* const f = resolveField(vm, owner, u16(pc + 1), true);
	if (!f) {
		goto thrown;
	}
	READY(f->owner);
	bool const two = f->desc[0] == 'J' || f->desc[0] == 'D';
	if (vm->classStates[f->owner->id] == CLASS_READY) {
		code[pc - code] = (uint8_t) (put ? Q_PUTSTATIC + two : Q_GETSTATIC + two);
	}
	if (put) {
		sp -= 1 + two;
		memcpy(&vm->statics[f->at], sp, two ? 8 : 4);
	} else {
		memcpy(sp, &vm->statics[f->at], two ? 8 : 4);
		sp += 1 + two;
	}
	ON(3);
}
q_getstatic: *sp++ = vm->statics[constants[u16(pc + 1)].at]; ON(3);
q_getstatic2: setSlot64(sp, slot64(&vm->statics[constants[u16(pc + 1)].at])); sp += 2; ON(3);
q_putstatic: vm->statics[constants[u16(pc + 1)].at] = *--sp; ON(3);
q_putstatic2: sp -= 2; setSlot64(&vm->statics[constants[u16(pc + 1)].at], slot64(sp)); ON(3);

op_getfield: op_putfield: {
	bool const put = *pc == 181;
	PAY();
	SAVE();
	const struct Field* const f = resolveField(vm, owner, u16(pc + 1), false);
	if (!f) {
		goto thrown;
	}
	bool const two = f->desc[0] == 'J' || f->desc[0] == 'D';
	uint8_t* const rewritten = code + (pc - code);
	rewritten[0] = (uint8_t) (put ? Q_PUTFIELD + two : Q_GETFIELD + two);
	setOwn16(rewritten + 1, f->at);
	NEXT;
}
q_getfield: { uint32_t const ref = (uint32_t) sp[-1]; NULL_CHECK(ref); memcpy(&sp[-1], AT(ref + own16(pc + 1)), 4); ON(3); }
q_getfield2: { uint32_t const ref = (uint32_t) sp[-1]; NULL_CHECK(ref); memcpy(&sp[-1], AT(ref + own16(pc + 1)), 8); sp++; ON(3); }
q_putfield: { uint32_t const ref = (uint32_t) sp[-2]; NULL_CHECK(ref); memcpy(AT(ref + own16(pc + 1)), &sp[-1], 4); sp -= 2; ON(3); }
q_putfield2: { uint32_t const ref = (uint32_t) sp[-3]; NULL_CHECK(ref); memcpy(AT(ref + own16(pc + 1)), &sp[-2], 8); sp -= 3; ON(3); }

	struct Method* callee;
op_invokevirtual: {
	PAY();
	SAVE();
	callee = resolveMethod(vm, owner, u16(pc + 1), false);
	if (!callee) {
		goto thrown;
	}
	code[pc - code] = callee->owner->flags & ACC_INTERFACE ? Q_INVOKEINTERFACE : callee->index >= 0 ? Q_INVOKEVIRTUAL : Q_INVOKESPECIAL;
	NEXT;
}
op_invokeinterface: {
	PAY();
	SAVE();
	callee = resolveMethod(vm, owner, u16(pc + 1), false);
	if (!callee) {
		goto thrown;
	}
	code[pc - code] = Q_INVOKEINTERFACE;
	NEXT;
}
op_invokespecial: {
	PAY();
	SAVE();
	callee = resolveMethod(vm, owner, u16(pc + 1), false);
	if (!callee) {
		goto thrown;
	}
	// super.method() is the nearest superclass's now, whichever had it when the game was compiled
	struct Method* nearest = callee;
	if (callee->index >= 0 && callee->owner != owner && isSubclass(owner, callee->owner) && owner->super) {
		nearest = findMethod(owner->super, callee->name, callee->desc);
		nearest = nearest && !(nearest->flags & ACC_STATIC) ? nearest : callee;
	}
	if (nearest == callee) {
		code[pc - code] = Q_INVOKESPECIAL;
	}
	callee = nearest;
	goto callSpecial;
}
op_invokestatic: {
	PAY();
	SAVE();
	callee = resolveMethod(vm, owner, u16(pc + 1), true);
	if (!callee) {
		goto thrown;
	}
	READY(callee->owner);
	if (vm->classStates[callee->owner->id] == CLASS_READY) {
		code[pc - code] = Q_INVOKESTATIC;
	}
	goto call;
}
q_invokestatic: callee = constants[u16(pc + 1)].v.method; goto call;
q_invokespecial: callee = constants[u16(pc + 1)].v.method;
callSpecial: NULL_CHECK(sp[-callee->argSlots]); goto call;
q_invokevirtual: {
	const struct Method* const named = constants[u16(pc + 1)].v.method;
	uint32_t const ref = (uint32_t) sp[-named->argSlots];
	NULL_CHECK(ref);
	uint32_t type;
	memcpy(&type, AT(ref), 4);
	const struct Class* const c = classOfType(vm, type);
	if ((uint32_t) named->index >= c->tableCount) {
		goto op_bad;
	}
	callee = c->table[named->index];
	if (callee->desc != named->desc) {
		goto op_bad;
	}
	goto call;
}
q_invokeinterface: {
	const struct Method* const named = constants[u16(pc + 1)].v.method;
	uint32_t const ref = (uint32_t) sp[-named->argSlots];
	NULL_CHECK(ref);
	uint32_t type;
	memcpy(&type, AT(ref), 4);
	callee = findInterface(vm, type, named);
	if (!callee) {
		THROW("java/lang/IncompatibleClassChangeError", "%s.%s", named->owner->name, named->name);
	}
}
	// (invokeinterface has two more bytes, and is also what an invokevirtual of an interface's method becomes)
	#define CALL_LENGTH (*pc == Q_INVOKEINTERFACE && method->depths[pc - code + 3] == NO_DEPTH ? 5 : 3)
call: {
	left -= (int32_t) (pc - since) + CALL_COST;
	since = pc;
	Ref lock = 0;
	if (__builtin_expect(!callee->plain, 0)) {
		SAVE();
		if (callee->flags & ACC_ABSTRACT) {
			throwNew(vm, "java/lang/AbstractMethodError", "%s.%s", callee->owner->name, callee->name);
			goto thrown;
		}
		if (callee->flags & ACC_SYNCHRONIZED) {
			lock = callee->flags & ACC_STATIC ? mirrorOf(vm, TYPE(callee->owner->id, 0)) : (Ref) sp[-callee->argSlots];
			if (!lock) {
				goto thrown;
			}
			if (!lockObject(vm, lock)) {
				blockOn(vm, lock);
				return;
			}
		}
		if (callee->flags & ACC_NATIVE) {
			if (!callee->native) {
				throwNew(vm, "java/lang/UnsatisfiedLinkError", "%s.%s%s", callee->owner->name, callee->name, callee->desc);
				goto thrown;
			}
			s->recentAt = 0;
			s->left -= NATIVE_COST;
			int32_t* const arguments = sp - callee->argSlots;
			enum NativeDone const done = callee->native(vm, arguments);
			if (lock) {
				unlockObject(vm, lock);
			}
			if (done == NATIVE_THROW) {
				goto thrown;
			}
			if (done == NATIVE_RETRY) {
				if (t->state != THREAD_READY || s->left <= 0) {
					return;
				}
				LOAD();
				NEXT;
			}
			left = s->left;
			int const returns = callee->returns == 'V' ? 0 : callee->returns == 'J' || callee->returns == 'D' ? 2 : 1;
			pc += CALL_LENGTH;
			since = pc;
			if (done == NATIVE_CALLED) {
				frame[FRAME_PC] = (int32_t) (pc - code);
				LOAD();
				if (left <= 0) {
					goto stop;
				}
				NEXT;
			}
			sp = arguments + returns;
			if (done == NATIVE_SWITCH || left <= 0) {
				goto stop;
			}
			NEXT;
		}
		if (!checkMethod(vm, callee)) {
			if (lock) {
				unlockObject(vm, lock);
			}
			throwNew(vm, "java/lang/VerifyError", "%s.%s", callee->owner->name, callee->name);
			goto thrown;
		}
	}
	int32_t* const calledLocals = sp - callee->argSlots;
	int32_t* const called = calledLocals + callee->maxLocals;
	if (__builtin_expect(called + FRAME_SLOTS + callee->maxStack > stack + STACK_SLOTS, 0)) {
		SAVE();
		if (lock) {
			unlockObject(vm, lock);
		}
		throwNew(vm, "java/lang/StackOverflowError", NULL);
		goto thrown;
	}
	// (Its other variables start at 0, though none is read before it's set: a save state has them)
	for (int32_t* p = sp; p < called; p++) {
		*p = 0;
	}
	pc += CALL_LENGTH;
	frame[FRAME_PC] = (int32_t) (pc - code);
	called[FRAME_METHOD] = (int32_t) callee->id;
	called[FRAME_PREVIOUS] = (int32_t) (frame - stack);
	called[FRAME_PC] = 0;
	called[FRAME_LOCK] = (int32_t) lock;
	called[FRAME_CLASS] = 0;
	frame = called;
	t->frame = (int32_t) (frame - stack);
	sp = called + FRAME_SLOTS;
	locals = calledLocals;
	method = callee;
	code = method->code;
	owner = method->owner;
	constants = owner->constants;
	pc = since = code;
	if (left <= 0) {
		goto stop;
	}
	NEXT;
}

	// Back to the method that called, unless there's a lock to give back, a class that's ready now, or no such method.
	// What the caller gets goes where this one's variables were, or its frame if it had none.
	#define RETURN(slots, give) \
		if (__builtin_expect(!(frame[FRAME_LOCK] | frame[FRAME_CLASS]) && frame[FRAME_PREVIOUS] >= 0, 1)) { \
			left -= (int32_t) (pc - since) + CALL_COST / 2; \
			frame[FRAME_PC] = (int32_t) (pc - code); \
			t->frame = frame[FRAME_PREVIOUS]; \
			give; \
			sp = locals + (slots); \
			frame = stack + t->frame; \
			method = vm->methods[frame[FRAME_METHOD]]; \
			code = method->code; \
			owner = method->owner; \
			constants = owner->constants; \
			locals = frame - method->maxLocals; \
			pc = since = code + frame[FRAME_PC]; \
			if (__builtin_expect(left <= 0, 0)) goto stop; \
			NEXT; \
		}
op_return1: {
	int32_t const v = sp[-1];
	RETURN(1, locals[0] = v)
	PAY();
	SAVE();
	popFrame(vm, t, false);
	stack[t->sp++] = v;
	goto backToCaller;
}
op_return2: {
	int64_t const v = slot64(sp - 2);
	RETURN(2, setSlot64(locals, v))
	PAY();
	SAVE();
	popFrame(vm, t, false);
	setSlot64(stack + t->sp, v);
	t->sp += 2;
	goto backToCaller;
}
op_return0:
	RETURN(0, (void) 0)
	PAY();
	SAVE();
	popFrame(vm, t, false);
backToCaller:
	s->left -= CALL_COST / 2;
	if (t->frame < 0) {
		endThread(vm, t);
		return;
	}
	LOAD();
	if (left <= 0) {
		goto stop;
	}
	NEXT;

op_new: {
	PAY();
	SAVE();
	uint32_t const type = resolveType(vm, owner, u16(pc + 1));
	if (type == TYPE_NONE) {
		goto thrown;
	}
	struct Class* const c = classOfType(vm, type);
	if (type >> 16 || (c->flags & (ACC_ABSTRACT | ACC_INTERFACE))) {
		THROW("java/lang/InstantiationError", "%s", c->name);
	}
	READY(c);
	if (vm->classStates[c->id] == CLASS_READY) {
		code[pc - code] = Q_NEW;
	}
	goto makeObject;
}
q_new:
	PAY();
	SAVE();
makeObject: {
	s->recentAt = 0;
	Ref const made = newObject(vm, vm->classes[TYPE_ID(constants[u16(pc + 1)].v.type)]);
	if (!made) {
		goto thrown;
	}
	left = s->left;
	*sp++ = (int32_t) made;
	ON(3);
}
op_newarray: op_anewarray: {
	bool const primitive = *pc == 188;
	PAY();
	SAVE();
	uint32_t type = primitive ? TYPE(pc[1] - 3, 1) : resolveType(vm, owner, u16(pc + 1));
	if (type == TYPE_NONE) {
		goto thrown;
	}
	s->recentAt = 0;
	type += primitive ? 0 : TYPE(0, 1);
	if (sp[-1] < 0) {
		THROW("java/lang/NegativeArraySizeException", "%d", sp[-1]);
	}
	Ref const made = newArray(vm, type, sp[-1]);
	if (!made) {
		goto thrown;
	}
	left = s->left;
	sp[-1] = (int32_t) made;
	ON(primitive ? 2 : 3);
}
op_multianewarray: {
	int const dims = pc[3];
	PAY();
	SAVE();
	uint32_t const type = resolveType(vm, owner, u16(pc + 1));
	if (type == TYPE_NONE) {
		goto thrown;
	}
	int32_t* const sizes = sp - dims;
	if (TYPE_DIMS(type) < (unsigned) dims) {
		goto op_bad;
	}
	for (int i = 0; i < dims; i++) {
		if (sizes[i] < 0) {
			THROW("java/lang/NegativeArraySizeException", "%d", sizes[i]);
		}
	}
	s->recentAt = 0;
	// The outer one first, each reached from the one before it so the collector sees them all: at[i] is where
	// the next one made for dimension i goes in the one it's in
	Ref const made = newArray(vm, type, sizes[0]);
	if (!made) {
		goto thrown;
	}
	s->roots[0] = made;
	Ref in[256];
	int32_t at[256];
	int depth = 0;
	bool full = true;
	in[0] = made;
	at[0] = 0;
	while (depth >= 0 && full) {
		if (depth == dims - 1 || at[depth] >= sizes[depth]) {
			depth--;
			continue;
		}
		Ref const inner = newArray(vm, type - (uint32_t) TYPE(0, depth + 1), sizes[depth + 1]);
		full = inner != 0;
		if (full) {
			put32(vm, in[depth] + ARRAY_HEADER + (uint32_t) at[depth]++ * 4, inner);
			depth++;
			in[depth] = inner;
			at[depth] = 0;
		}
	}
	s->roots[0] = 0;
	if (!full) {
		goto thrown;
	}
	left = s->left;
	sp = sizes;
	*sp++ = (int32_t) made;
	ON(4);
}
op_arraylength: { uint32_t const ref = (uint32_t) sp[-1]; NULL_CHECK(ref); memcpy(&sp[-1], AT(ref + 8), 4); ON(1); }
op_athrow: {
	Ref const thrown = (Ref) sp[-1];
	NULL_CHECK(thrown);
	PAY();
	SAVE();
	s->pending = thrown;
	goto thrown;
}
op_checkcast: op_instanceof: {
	PAY();
	SAVE();
	if (resolveType(vm, owner, u16(pc + 1)) == TYPE_NONE) {
		goto thrown;
	}
	code[pc - code] = *pc == 192 ? Q_CHECKCAST : Q_INSTANCEOF;
	NEXT;
}
q_checkcast: {
	uint32_t const ref = (uint32_t) sp[-1];
	if (ref) {
		uint32_t type;
		memcpy(&type, AT(ref), 4);
		uint32_t const to = constants[u16(pc + 1)].v.type;
		if (type != to && !isAssignable(vm, type, to)) {
			char name[256];
			typeName(vm, type, name, sizeof(name));
			THROW("java/lang/ClassCastException", "%s", name);
		}
	}
	ON(3);
}
q_instanceof: {
	uint32_t const ref = (uint32_t) sp[-1];
	uint32_t type = 0;
	if (ref) {
		memcpy(&type, AT(ref), 4);
	}
	sp[-1] = ref && isAssignable(vm, type, constants[u16(pc + 1)].v.type);
	ON(3);
}
op_monitorenter: {
	Ref const ref = (Ref) sp[-1];
	NULL_CHECK(ref);
	if (!lockObject(vm, ref)) {
		PAY();
		SAVE();
		blockOn(vm, ref);
		return;
	}
	sp--;
	ON(1);
}
op_monitorexit: {
	Ref const ref = (Ref) sp[-1];
	NULL_CHECK(ref);
	if (!unlockObject(vm, ref)) {
		THROW("java/lang/IllegalMonitorStateException", NULL);
	}
	sp--;
	ON(1);
}

nullPointer: THROW("java/lang/NullPointerException", NULL);
badIndex: THROW("java/lang/ArrayIndexOutOfBoundsException", "%d", wrong);
divideByZero: THROW("java/lang/ArithmeticException", "/ by zero");
op_bad: THROW("java/lang/VerifyError", "%s.%s", method->owner->name, method->name);

thrown:
	s->left -= CALL_COST;
	if (!unwind(vm)) {
		return;
	}
	LOAD();
	if (left > 0) {
		NEXT;
	}
stop:
	PAY();
	SAVE();
}
