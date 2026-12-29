#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Writes src/vm/codepages.inc: the letters of the encodings that phones sold in Russia, China and central Europe read,
# from Python's own codecs. The names' order is Encoding.java's.
import sys

SINGLE = ['cp1251', 'koi8_r', 'iso8859_5', 'cp1250', 'iso8859_2', 'cp1252', 'iso8859_15', 'cp1253', 'iso8859_7', 'cp1254', 'iso8859_9', 'cp866']
DOUBLE = [('gbk', 'gb18030'), ('big5', 'cp950')]


def letter(raw, codec):
    try:
        text = raw.decode(codec)
    except UnicodeDecodeError:
        return 0
    return ord(text) if len(text) == 1 and ord(text) < 0x10000 else 0


def rows(values):
    out = []
    for i in range(0, len(values), 20):
        out.append('\t' + ','.join('%#x' % v if v else '0' for v in values[i:i + 20]) + ',')
    return '\n'.join(out)


with open(sys.argv[1] if len(sys.argv) > 1 else 'src/vm/codepages.inc', 'w') as f:
    f.write('// Made by tools/mkcodepages.py: each encoding\'s letters from byte 0x80 on, 0 for none\n')
    f.write('static const uint16_t singles[%d][128] = {\n' % len(SINGLE))
    for codec in SINGLE:
        f.write('\t{  // %s\n%s\n\t},\n' % (codec, rows([letter(bytes([b]), codec) for b in range(128, 256)])))
    f.write('};\n// and those of two bytes, the first from 0x81 and the second from 0x40\n')
    f.write('static const uint16_t doubles[%d][126 * 191] = {\n' % len(DOUBLE))
    for name, codec in DOUBLE:
        f.write('\t{  // %s\n%s\n\t},\n' % (name, rows([letter(bytes([a, b]), codec) for a in range(0x81, 0xff) for b in range(0x40, 0xff)])))
    f.write('};\n')
