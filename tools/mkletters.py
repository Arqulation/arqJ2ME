#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""Makes src/phone/letters.bin, the Chinese, Japanese and Korean letters the phone's font hasn't, from Noto Sans CJK (SIL
Open Font License 1.1). Needs Pillow.

usage: mkletters.py [NotoSansCJK-Regular.ttc]

The file: how many letters (32 bits, little-endian), then packed by deflate: their codes (16 bits each, big-endian, in
order) and their pictures, SIZE x SIZE dots of one bit, each row as what differs from the one above it."""
import os
import sys
import zlib

from PIL import Image, ImageDraw, ImageFont

SIZE = 24
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def letters(encoding, first, second):
    found = set()
    for a in first:
        for b in second:
            try:
                text = bytes((a, b)).decode(encoding)
            except UnicodeDecodeError:
                continue
            if len(text) == 1:
                found.add(ord(text))
    return found


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc"
    font = ImageFont.truetype(path, SIZE, index=2)   # (2: with the shapes of simplified Chinese)
    high = range(0xA1, 0xFF)
    # What the phones of each country had: GB 2312, JIS X 0208, the first level of Big5, and KS X 1001
    codes = letters("gb2312", high, high) | letters("euc_jp", range(0xA1, 0xF5), high) | letters("euc_kr", high, high)
    codes |= letters("big5", range(0xA1, 0xC7), [*range(0x40, 0x7F), *high])
    codes = sorted(c for c in codes if 0x2000 <= c < 0xE000 or 0xF900 <= c < 0xFFF0)
    data = bytearray(b"".join(c.to_bytes(2, "big") for c in codes))
    for c in codes:
        picture = Image.new("L", (SIZE, SIZE))
        ImageDraw.Draw(picture).text((0, round(SIZE * 0.88)), chr(c), font=font, fill=255, anchor="ls")
        dots, above = picture.tobytes(), 0
        for y in range(SIZE):
            row = 0
            for v in dots[y * SIZE:(y + 1) * SIZE]:
                row = row << 1 | (v >= 112)
            data += (row ^ above).to_bytes(SIZE // 8, "big")
            above = row
    pack = zlib.compressobj(9, zlib.DEFLATED, -15)
    packed = pack.compress(bytes(data)) + pack.flush()
    with open(os.path.join(ROOT, "src", "phone", "letters.bin"), "wb") as f:
        f.write(len(codes).to_bytes(4, "little") + packed)
    print(f"{len(codes)} letters, {len(packed)} bytes")


main()
