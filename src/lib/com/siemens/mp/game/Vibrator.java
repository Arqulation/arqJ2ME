/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import arq.Phone;

public class Vibrator {
    public Vibrator() {
    }

    public static void triggerVibrator(int ms) {
        Phone.vibrate(ms < 0 ? 0 : ms > 60000 ? 60000 : ms);
    }

    public static void startVibrator() {
        Phone.vibrate(60000);
    }

    public static void stopVibrator() {
        Phone.vibrate(0);
    }
}
