/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

// MIDP's canvas, on the whole screen
public abstract class Canvas extends javax.microedition.lcdui.Canvas {
    protected Canvas() {
        setFullScreenMode(true);
    }

    public void setCenterKeyIcon(char icon) {
    }
}
