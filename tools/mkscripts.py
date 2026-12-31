#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""Makes src/phone/scripts.ttf, the Hebrew, Arabic, Thai and Devanagari letters the phone's font hasn't, from the Noto Sans
fonts of each (SIL Open Font License 1.1): one font with those letters' outlines and widths and nothing else. Also
src/phone/joined.inc: which of Devanagari's letters are written as one, by the rules in that font. Such a shape has no
code in Unicode, so it's given one from JOINED on.

usage: mkscripts.py [the folder with NotoSansHebrew-Regular.ttf and the others]"""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# (Arabic with the shapes its letters have in a word, which have codes of their own: scripts.c chooses among them)
FONTS = [
    ("Hebrew", [(0x5B0, 0x5F5), (0xFB1D, 0xFB50)]),
    ("Arabic", [(0x600, 0x700), (0xFB50, 0xFC00), (0xFE70, 0xFEFD)]),
    ("Thai", [(0xE01, 0xE5C)]),
    ("Devanagari", [(0x900, 0x980)]),
]

JOINED = 0xF400
# (By their numbers in Noto Sans Devanagari's list: letters that are always one, with an R after them, halves, halves with
# that R, pairs one above the other, pairs of a half and a letter, vowels below, R above with a dot, and vowels with that)
STAGES = [3, 5, 11, 12, 19, 21, 23, 103, 29, 30]
REPH = 4   # (an R before others, written above them)


class Font:
    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()
        self.tables = {}
        for i in range(self.number(4)):
            tag, _, at, size = struct.unpack(">4sIII", self.data[12 + 16 * i:28 + 16 * i])
            self.tables[tag.decode()] = at, size
        self.units = self.number(self.tables["head"][0] + 18)
        self.long = self.number(self.tables["head"][0] + 50)
        self.wide = self.number(self.tables["hhea"][0] + 34)
        self.codes = self.read_codes()

    def number(self, at):
        return struct.unpack(">H", self.data[at:at + 2])[0]

    def read_codes(self):
        start, found = self.tables["cmap"][0], {}
        for i in range(self.number(start + 2)):
            at = start + struct.unpack(">I", self.data[start + 8 + 8 * i:start + 12 + 8 * i])[0]
            if self.number(at) != 4:
                continue
            count = self.number(at + 6) // 2
            for n in range(count):
                last, first, delta, where = (self.number(at + 14 + 2 * n + 2 * count * k + 2 * (k > 0)) for k in range(4))
                for code in range(first, last + 1):
                    glyph = code
                    if where:
                        glyph = self.number(at + 16 + 6 * count + 2 * n + where + 2 * (code - first))
                    if glyph or not where:
                        glyph = (glyph + delta) & 0xFFFF
                    if glyph:
                        found[code] = glyph
        return found

    def rules(self, number):
        """What a list of ligatures makes of which glyphs, in its order"""
        start = self.tables["GSUB"][0]
        lists = start + self.number(start + 8)
        at = lists + self.number(lists + 2 + 2 * number)
        assert self.number(at) == 4
        for i in range(self.number(at + 4)):
            table = at + self.number(at + 6 + 2 * i)
            cover = table + self.number(table + 2)
            if self.number(cover) == 1:
                firsts = [self.number(cover + 4 + 2 * k) for k in range(self.number(cover + 2))]
            else:
                firsts = [g for k in range(self.number(cover + 2)) for g in range(self.number(cover + 4 + 6 * k), self.number(cover + 6 + 6 * k) + 1)]
            for k, first in enumerate(firsts):
                entry = table + self.number(table + 6 + 2 * k)
                for n in range(self.number(entry)):
                    rule = entry + self.number(entry + 2 + 2 * n)
                    yield [first] + [self.number(rule + 4 + 2 * m) for m in range(self.number(rule + 2) - 1)], self.number(rule)

    def outline(self, glyph):
        at = self.tables["loca"][0]
        if self.long:
            a, b = struct.unpack(">II", self.data[at + 4 * glyph:at + 4 * glyph + 8])
        else:
            a, b = self.number(at + 2 * glyph) * 2, self.number(at + 2 * glyph + 2) * 2
        return bytearray(self.data[self.tables["glyf"][0] + a:self.tables["glyf"][0] + b])

    def measure(self, glyph):
        at = self.tables["hmtx"][0]
        advance = self.number(at + 4 * min(glyph, self.wide - 1))
        bearing = self.number(at + 4 * glyph + 2 if glyph < self.wide else at + 4 * self.wide + 2 * (glyph - self.wide))
        return struct.pack(">HH", advance, bearing)


def bare(outline):
    """A plain outline without its instructions, which nothing here runs"""
    at = 10 + 2 * struct.unpack(">h", outline[:2])[0]
    size = struct.unpack(">H", outline[at:at + 2])[0]
    return outline[:at] + b"\0\0" + outline[at + 2 + size:]


def parts(outline):
    """Where the numbers of the glyphs an outline is made of are, and where they end"""
    at, found = 10, []
    while True:
        flags = struct.unpack(">H", outline[at:at + 2])[0]
        found.append(at + 2)
        at += (8 if flags & 1 else 6) + (2 if flags & 8 else 4 if flags & 0x40 else 8 if flags & 0x80 else 0)
        outline[found[-1] - 2:found[-1]] = struct.pack(">H", flags & ~0x100)
        if not flags & 0x20:
            return found, at


def join(font, codes, add):
    known = {glyph: code for code, glyph in font.codes.items() if 0x900 <= code < 0x980 or code == 0x200D}
    count, lines = 0, []

    def code(glyph):
        nonlocal count
        if glyph not in known:
            known[glyph] = JOINED + count
            codes[JOINED + count] = add(glyph)
            count += 1
        return known[glyph]

    (_, reph), = font.rules(REPH)
    code(reph)
    for stage, number in enumerate(STAGES):
        for parts, made in font.rules(number):
            # (Five at most, and only of what there can be by then)
            if all(p in known for p in parts):
                assert len(parts) <= 5
                lines.append(f"\t{{ {stage}, {{ " + ", ".join(f"0x{known[p]:X}" for p in parts) + f" }}, 0x{code(made):X} }},\n")
    with open(os.path.join(ROOT, "src", "phone", "joined.inc"), "w") as f:
        f.write("// Made by tools/mkscripts.py from Noto Sans Devanagari (SIL Open Font License 1.1): what's written as one, stage by stage\n")
        f.writelines(lines)
    print(f"{len(lines)} rules, {count} joined shapes")


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/truetype/noto"
    outlines, measures, codes = [bytearray()], [struct.pack(">HH", 0, 0)], {}
    for name, ranges in FONTS:
        font, made = Font(os.path.join(folder, f"NotoSans{name}-Regular.ttf")), {}
        assert font.units == 1000

        def add(glyph):
            if glyph not in made:
                made[glyph] = number = len(outlines)
                outlines.append(bytearray())
                measures.append(font.measure(glyph))
                outline = font.outline(glyph)
                if outline and outline[0] & 0x80:
                    where, end = parts(outline)
                    for at in where:
                        outline[at:at + 2] = struct.pack(">H", add(struct.unpack(">H", outline[at:at + 2])[0]))
                    outline = outline[:end]
                elif outline:
                    outline = bare(outline)
                outlines[number] = outline + bytes(-len(outline) % 4)
            return made[glyph]

        for first, end in ranges:
            for code in range(first, end):
                if code in font.codes:
                    codes[code] = add(font.codes[code])
        if name == "Devanagari":
            join(font, codes, add)
    runs = []
    for code in sorted(codes):
        if runs and code == runs[-1][1] + 1 and codes[code] - code == runs[-1][2]:
            runs[-1][1] = code
        else:
            runs.append([code, code, codes[code] - code])
    runs.append([0xFFFF, 0xFFFF, 1])
    count = len(runs)
    table = struct.pack(">HHHHHHH", 4, 16 + 8 * count, 0, 2 * count, 0, 0, 0)
    # (The search fields: the largest power of two in the count, and so on)
    power = 1 << count.bit_length() - 1
    table = table[:8] + struct.pack(">HHH", 2 * power, count.bit_length() - 1, 2 * (count - power))
    table += struct.pack(f">{count}H", *(r[1] for r in runs)) + b"\0\0" + struct.pack(f">{count}H", *(r[0] for r in runs))
    table += struct.pack(f">{count}H", *(r[2] & 0xFFFF for r in runs)) + bytes(2 * count)
    places, at = [], 0
    for outline in outlines:
        places.append(at)
        at += len(outline)
    places.append(at)
    head = bytearray(54)
    struct.pack_into(">IIIIHH", head, 0, 0x10000, 0x10000, 0, 0x5F0F3CF5, 0, 1000)
    struct.pack_into(">hhh", head, 48, 0, 1, 0)
    hhea = bytearray(36)
    struct.pack_into(">Ihhh", hhea, 0, 0x10000, 1100, -450, 0)
    struct.pack_into(">H", hhea, 34, len(outlines))
    tables = {
        "cmap": struct.pack(">HHHHI", 0, 1, 3, 1, 12) + table, "glyf": b"".join(outlines), "head": bytes(head), "hhea": bytes(hhea),
        "hmtx": b"".join(measures), "loca": struct.pack(f">{len(places)}I", *places), "maxp": struct.pack(">IH", 0x5000, len(outlines)),
    }
    made, at = struct.pack(">IHHHH", 0x10000, len(tables), 64, 2, 16 * len(tables) - 64), 12 + 16 * len(tables)
    body = b""
    for tag, data in tables.items():
        made += struct.pack(">4sIII", tag.encode(), 0, at + len(body), len(data))
        body += data + bytes(-len(data) % 4)
    with open(os.path.join(ROOT, "src", "phone", "scripts.ttf"), "wb") as f:
        f.write(made + body)
    print(f"{len(codes)} letters, {len(outlines)} outlines, {len(made + body)} bytes")


main()
