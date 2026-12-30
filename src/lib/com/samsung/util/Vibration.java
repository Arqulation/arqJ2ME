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

    // (1 to 5, but phones took no notice of it, and games give others)
    public static void start(int seconds, int strength) {
        if (seconds < 0) {
            throw new IllegalArgumentException();
        }
        Phone.vibrate(seconds > 60 ? 60000 : seconds * 1000);
    }

    public static void stop() {
        Phone.vibrate(0);
    }
}
