/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

import java.io.IOException;

// A .bmp of up to 256 colors. Color 0 is see-through where a face says so.
public class Texture {
    final boolean model;
    byte[] pixels;             // with both sides made up to powers of two
    int[] palette;
    int[] keyed;               // the same with color 0 clear
    int width;
    int height;

    public Texture(byte[] b, boolean isForModel) {
        model = isForModel;
        if (b == null) {
            throw new NullPointerException();
        }
        try {
            load(b);
        } catch (ArrayIndexOutOfBoundsException e) {
            throw Bits.bad(b);
        }
    }

    public Texture(String name, boolean isForModel) throws IOException {
        this(Bits.read(name), isForModel);
    }

    private void load(byte[] b) {
        Bits in = new Bits(b, 10);
        int from = in.word();
        int header = in.word();
        int w = in.word();
        int h = in.word();
        in.half();
        int bits = in.half();
        int packed = in.word();
        boolean down = h < 0;
        h = Math.abs(h);
        if (b[0] != 'B' || b[1] != 'M' || w < 1 || h < 1 || w > 1024 || h > 1024 || (bits != 8 && bits != 4 && bits != 1) || packed != 0) {
            throw Bits.bad(b);
        }
        in.at = 46;
        int colors = in.word();
        colors = colors <= 0 || colors > 1 << bits ? 1 << bits : colors;
        palette = new int[256];
        in.at = 14 + header;
        from = Math.max(from, in.at + colors * 4);      // (some games say the pixels start where the colors do)
        for (int i = 0; i < colors; i++) {
            palette[i] = in.word() | 0xFF000000;
        }
        keyed = new int[256];
        System.arraycopy(palette, 0, keyed, 0, 256);
        keyed[0] &= 0xFFFFFF;
        for (width = 1; width < w; width *= 2) {
        }
        for (height = 1; height < h; height *= 2) {
        }
        pixels = new byte[width * height];
        int stride = (w * bits + 31) / 32 * 4;
        for (int y = 0; y < h; y++) {
            int row = from + (down ? y : h - 1 - y) * stride;
            if (bits == 8) {
                System.arraycopy(b, row, pixels, y * width, w);
                continue;
            }
            for (int x = 0; x < w; x++) {
                int i = x * bits;
                pixels[y * width + x] = (byte) ((b[row + (i >> 3)] & 255) >> 8 - bits - (i & 7) & (1 << bits) - 1);
            }
        }
    }

    public final void dispose() {
        pixels = null;
    }
}
