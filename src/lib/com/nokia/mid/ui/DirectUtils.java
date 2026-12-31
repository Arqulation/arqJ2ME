/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.ui;

import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class DirectUtils {
    private DirectUtils() {
    }

    // The one that's nearest to so many dots high (as games call it, with a face, a style and 20)
    public static Font getFont(int face, int style, int height) {
        int[] sizes = { Font.SIZE_SMALL, Font.SIZE_MEDIUM, Font.SIZE_LARGE };
        Font best = null;
        for (int i = 0; i < sizes.length; i++) {
            Font f = Font.getFont(face, style, sizes[i]);
            if (best == null || Math.abs(f.getHeight() - height) < Math.abs(best.getHeight() - height)) {
                best = f;
            }
        }
        return best;
    }

    public static DirectGraphics getDirectGraphics(Graphics g) {
        return g;   // (the same one on phones too: a game casts it back)
    }

    public static Image createImage(byte[] data, int from, int count) {
        return Image.makeFrom(data, from, count);
    }

    public static Image createImage(int width, int height, int argb) {
        return Image.make(width, height, argb);
    }
}
