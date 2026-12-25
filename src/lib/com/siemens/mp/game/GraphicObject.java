/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import com.siemens.mp.misc.NativeMem;

public class GraphicObject extends NativeMem {
    private boolean visible = true;

    protected GraphicObject() {
    }

    public void setVisible(boolean visible) {
        this.visible = visible;
    }

    public boolean getVisible() {
        return visible;
    }

    // At x, y of the drawing area whose corner is there
    void paint(javax.microedition.lcdui.Graphics g, int x, int y) {
    }

    // One bit a dot, black where it's set, see-through where the mask's isn't
    static javax.microedition.lcdui.Image picture(byte[] dots, byte[] mask, int width, int height) {
        int[] made = new int[width * height];
        for (int i = 0; i < made.length; i++) {
            int bit = 7 - (i & 7);
            made[i] = mask != null && (mask[i >> 3] >> bit & 1) == 0 ? 0 : (dots[i >> 3] >> bit & 1) != 0 ? 0xff000000 : -1;
        }
        return javax.microedition.lcdui.Image.createRGBImage(made, width, height, true);
    }

    // The mask's black dots show (null for all)
    static javax.microedition.lcdui.Image picture(javax.microedition.lcdui.Image dots, javax.microedition.lcdui.Image mask) {
        int w = dots.getWidth();
        int h = dots.getHeight();
        if (mask != null && (mask.getWidth() != w || mask.getHeight() != h)) {
            throw new IllegalArgumentException();
        }
        int[] made = new int[w * h];
        dots.getRGB(made, 0, w, 0, 0, w, h);
        if (mask != null) {
            int[] shows = new int[w * h];
            mask.getRGB(shows, 0, w, 0, 0, w, h);
            for (int i = 0; i < made.length; i++) {
                made[i] = (shows[i] & 0x80) != 0 ? 0 : made[i];
            }
        }
        return javax.microedition.lcdui.Image.createRGBImage(made, w, h, true);
    }
}
