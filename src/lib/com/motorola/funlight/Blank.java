/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.funlight;

// The region that isn't there
final class Blank implements Region {
    public int getID() {
        return FunLight.BLANK;
    }

    public int getControl() {
        return FunLight.QUEUED;
    }

    public void releaseControl() {
    }

    public int getColor() {
        return FunLight.BLACK;
    }

    public int setColor(int color) {
        return FunLight.QUEUED;
    }

    public int setColor(byte red, byte green, byte blue) {
        return FunLight.QUEUED;
    }
}
