/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package mmpp.media;

// The light behind an LG phone's screen, which is always on here
public final class BackLight {
    private static int color = 0xFFFFFF;

    private BackLight() {
    }

    public static void on(int timeout) {
    }

    public static void off() {
    }

    public static int numColors() {
        return 1;
    }

    public static void setColor(int rgb) {
        color = rgb;
    }

    public static int getColor() {
        return color;
    }
}
