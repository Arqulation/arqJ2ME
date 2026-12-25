/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.samsung.util;

import arq.Phone;

public final class LCDLight {
    private LCDLight() {
    }

    public static boolean isSupported() {
        return true;
    }

    public static void on(int seconds) {
        if (seconds < 0) {
            throw new IllegalArgumentException();
        }
        Phone.light(100);
    }

    public static void off() {
        Phone.light(0);
    }
}
