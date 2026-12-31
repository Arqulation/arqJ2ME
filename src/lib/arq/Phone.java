/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

// The phone as the C code has it (src/phone)
public final class Phone {
    public static final int NONE = 0;
    public static final int PRESS = 1;
    public static final int RELEASE = 2;
    public static final int REPEAT = 3;
    public static final int TOUCH = 4;
    public static final int DRAG = 5;
    public static final int LIFT = 6;
    public static final int TYPED = 7;
    public static final int SOUND = 8;

    public static final int STAR = 10;
    public static final int POUND = 11;
    public static final int UP = 12;
    public static final int DOWN = 13;
    public static final int LEFT = 14;
    public static final int RIGHT = 15;
    public static final int FIRE = 16;
    public static final int SOFT_LEFT = 17;
    public static final int SOFT_RIGHT = 18;
    public static final int CLEAR = 19;

    public static final int SIEMENS = 1;    // what layout() is for theirs

    // What each maker's phones send for the keys from UP on
    private static final short[][] CODES = {
        { -1, -2, -3, -4, -5, -6, -7, -8 },         // Nokia, Sony Ericsson, Samsung, some LG
        { -59, -60, -61, -62, -26, -1, -4, -12 },   // Siemens
        { -1, -6, -2, -5, -20, -21, -22, -8 },      // Motorola
        { -1, -2, -3, -4, -5, -202, -203, -8 },     // LG
    };

    private Phone() {
    }

    // One thread waits here for something to do: until unpark, or for ms when that isn't 0
    public static native void park(long ms);

    public static native void unpark();

    // The next event's type, with its two numbers in e[1] and e[2]
    public static native int event(int[] e);

    public static native int caller();
    public static native boolean blank();
    public static native int width();

    public static native int height();

    // The keys held, a bit for each
    public static native int keys();

    // Whose key codes it has: a row of CODES
    public static native int layout();

    public static native void vibrate(int ms);

    public static native void light(int level);

    // Whether there's something to type into on the screen
    public static native void typing(boolean on);

    // How it's tilted: what its sensor feels along x, y and z, in cm/s^2, into v when that isn't null. False when it has
    // no sensor.
    public static native boolean tilt(int[] v);

    // Whether the game wants to know
    public static native void sensing(boolean on);

    // Of the game's .jad or manifest, null when neither has it
    public static native String attribute(String name);

    // Part of a picture (w by h from sx, sy) to the screen at x, y
    public static native void flush(int[] pixels, int width, int height, int sx, int sy, int w, int h, int x, int y);

    // Copies a part of what's on the screen into a picture as big as the screen
    public static native void keep(int[] picture, int x, int y, int w, int h);

    public static int code(int key) {
        return key < 10 ? '0' + key : key == STAR ? '*' : key == POUND ? '#' : CODES[layout()][key - UP];
    }

    // The key with a code, -1 for none
    public static int key(int code) {
        if (code >= '0' && code <= '9') {
            return code - '0';
        }
        if (code == '*' || code == '#') {
            return code == '*' ? STAR : POUND;
        }
        short[] codes = CODES[layout()];
        for (int i = 0; i < codes.length; i++) {
            if (codes[i] == code) {
                return UP + i;
            }
        }
        return -1;
    }
}
