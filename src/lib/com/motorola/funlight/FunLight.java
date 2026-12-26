/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.funlight;

// Coloured lights around the phone. This one has none, which Motorola's had an answer for: no regions, and a blank one for
// whoever asks for one by its number.
public class FunLight {
    public static final int BLACK = 0x000000;
    public static final int BLANK = 0;
    public static final int BLUE = 0x0000FF;
    public static final int CYAN = 0x00FFFF;
    public static final int GREEN = 0x00FF00;
    public static final int IGNORED = 2;
    public static final int MAGENTA = 0xFF00FF;
    public static final int OFF = 0x000000;
    public static final int ON = 0xFFFFFF;
    public static final int QUEUED = 1;
    public static final int RED = 0xFF0000;
    public static final int SUCCESS = 0;
    public static final int WHITE = 0xFFFFFF;
    public static final int YELLOW = 0xFFFF00;

    private static final Region blank = new Blank();

    private FunLight() {
    }

    public static Region getRegion(int id) {
        return blank;
    }

    public static Region[] getRegions() {
        return null;
    }

    public static int[] getRegionsIDs() {
        return null;
    }

    public static int getControl() {
        return QUEUED;
    }

    public static void releaseControl() {
    }

    public static int setColor(int color) {
        return QUEUED;
    }

    public static int setColor(byte red, byte green, byte blue) {
        return QUEUED;
    }
}
