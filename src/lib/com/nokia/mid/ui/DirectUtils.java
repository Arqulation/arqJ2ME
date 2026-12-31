/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.ui;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class DirectUtils {
    private DirectUtils() {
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
