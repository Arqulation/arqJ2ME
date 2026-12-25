# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""A small assembler for class files, for the test programs' instructions that today's javac doesn't make.

A line is a label (name:), an instruction, or one of
  .class NAME                 .method NAME DESCRIPTOR STACK LOCALS (static, until .end)
  .catch FROM TO TARGET [CLASS]
Members are written Class.name descriptor, classes and labels by name, and text in quotes."""
import re
import struct

PLAIN = {}
for i, n in enumerate("""nop aconst_null iconst_m1 iconst_0 iconst_1 iconst_2 iconst_3 iconst_4 iconst_5 lconst_0 lconst_1 fconst_0
fconst_1 fconst_2 dconst_0 dconst_1""".split()):
    PLAIN[n] = i
for i, n in enumerate("pop pop2 dup dup_x1 dup_x2 dup2 dup2_x1 dup2_x2 swap iadd ladd".split()):
    PLAIN[n] = 87 + i
PLAIN.update(ladd=97, i2l=133, l2i=136, ireturn=172, **{"return": 177}, athrow=191, arraylength=190, isub=100, lsub=101)
LOCAL = dict(iload=21, lload=22, aload=25, istore=54, lstore=55, astore=58, ret=169)
JUMP = dict(ifeq=153, ifne=154, iflt=155, ifge=156, if_icmplt=161, goto=167, jsr=168, ifnull=198, ifnonnull=199)
WIDE_JUMP = dict(goto_w=200, jsr_w=201)
MEMBER = dict(getstatic=178, putstatic=179, invokevirtual=182, invokespecial=183, invokestatic=184)


class Pool:
    def __init__(self):
        self.items, self.index = [], {}

    def add(self, data):
        if data not in self.index:
            self.items.append(data)
            self.index[data] = len(self.items)
        return self.index[data]

    def text(self, s):
        b = s.encode()
        return self.add(b"\x01" + struct.pack(">H", len(b)) + b)

    def cls(self, s):
        return self.add(b"\x07" + struct.pack(">H", self.text(s)))

    def string(self, s):
        return self.add(b"\x08" + struct.pack(">H", self.text(s)))

    def member(self, tag, name, desc):
        of, _, name = name.rpartition(".")
        both = self.add(b"\x0c" + struct.pack(">HH", self.text(name), self.text(desc)))
        return self.add(bytes([tag]) + struct.pack(">HH", self.cls(of), both))


def assemble(source):
    pool, methods, name = Pool(), [], None
    method = None
    for line in source.split("\n"):
        line = line.split(";;")[0].strip()
        if not line:
            continue
        words = re.findall(r'"[^"]*"|\S+', line)
        op, args = words[0], words[1:]
        if op == ".class":
            name = args[0]
        elif op == ".method":
            method = dict(name=args[0], desc=args[1], stack=int(args[2]), locals=int(args[3]), code=bytearray(), labels={}, fix=[], catch=[])
        elif op == ".catch":
            method["catch"].append(args)
        elif op == ".end":
            code, labels = method["code"], method["labels"]
            for at, start, label, size in method["fix"]:
                code[at:at + size] = (labels[label] - start).to_bytes(size, "big", signed=True)
            data = struct.pack(">HHI", method["stack"], method["locals"], len(code)) + bytes(code) + struct.pack(">H", len(method["catch"]))
            for c in method["catch"]:
                data += struct.pack(">HHHH", labels[c[0]], labels[c[1]], labels[c[2]], pool.cls(c[3]) if len(c) > 3 else 0)
            data += struct.pack(">H", 0)
            methods.append(struct.pack(">HHHH", 9, pool.text(method["name"]), pool.text(method["desc"]), 1)
                           + struct.pack(">HI", pool.text("Code"), len(data)) + data)
        elif op.endswith(":"):
            method["labels"][op[:-1]] = len(method["code"])
        else:
            code = method["code"]
            start = len(code)
            wide = op == "wide"
            if wide:
                code.append(196)
                op, args = args[0], args[1:]
            if op in PLAIN:
                code.append(PLAIN[op])
            elif op in LOCAL:
                code += bytes([LOCAL[op]]) + int(args[0]).to_bytes(2 if wide else 1, "big")
            elif op == "iinc":
                size = 2 if wide else 1
                code += b"\x84" + int(args[0]).to_bytes(size, "big") + int(args[1]).to_bytes(size, "big", signed=True)
            elif op == "bipush":
                code += b"\x10" + int(args[0]).to_bytes(1, "big", signed=True)
            elif op == "sipush":
                code += b"\x11" + int(args[0]).to_bytes(2, "big", signed=True)
            elif op == "ldc_w":
                code += b"\x13" + struct.pack(">H", pool.string(args[0][1:-1]) if args[0][0] == '"' else pool.add(b"\x03" + struct.pack(">i", int(args[0]))))
            elif op in JUMP:
                method["fix"].append((start + 1, start, args[0], 2))
                code += bytes([JUMP[op], 0, 0])
            elif op in WIDE_JUMP:
                method["fix"].append((start + 1, start, args[0], 4))
                code += bytes([WIDE_JUMP[op], 0, 0, 0, 0])
            elif op in MEMBER:
                code += bytes([MEMBER[op]]) + struct.pack(">H", pool.member(9 if "static" in op and "invoke" not in op else 10, args[0], args[1]))
            else:
                raise ValueError(line)
    this, base = pool.cls(name), pool.cls("java/lang/Object")
    body = struct.pack(">HHHHH", 0x21, this, base, 0, 0) + struct.pack(">H", len(methods)) + b"".join(methods) + struct.pack(">H", 0)
    return name, struct.pack(">IHHH", 0xCAFEBABE, 3, 45, len(pool.items) + 1) + b"".join(pool.items) + body
