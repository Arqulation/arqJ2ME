/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.samsung.util;

import arq.Phone;

public final class Vibration {
    private Vibration() {
    }

    public static boolean isSupported() {
        return true;
    }

    public static void start(int seconds, int strength) {
        if (seconds < 0 || strength < 1 || strength > 5) {
            throw new IllegalArgumentException();
        }
        Phone.vibrate(seconds > 60 ? 60000 : seconds * 1000);
    }

    public static void stop() {
        Phone.vibrate(0);
    }
}
