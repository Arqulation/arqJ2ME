/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.funlight;

// A part of the phone with a light of its own
public interface Region {
    int getID();

    int getControl();

    void releaseControl();

    int getColor() throws FunLightException;

    int setColor(int color);

    int setColor(byte red, byte green, byte blue);
}
