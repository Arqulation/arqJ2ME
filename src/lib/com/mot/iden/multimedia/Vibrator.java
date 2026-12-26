/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mot.iden.multimedia;

import arq.Vibration;

// The vibrator of Motorola's iDEN phones. The last name is spelled as they did.
public class Vibrator extends Thread {
    public static final int MAX_VIBRATE_TIME = 500;
    public static final int MIN_PAUSE_TIME = 50;

    public void run() {
    }

    public static void vibratorOn() {
        Vibration.once(MAX_VIBRATE_TIME);
    }

    public static void vibratorOff() {
        Vibration.once(0);
    }

    public static void vibrateFor(int ms) {
        Vibration.once(Math.max(0, Math.min(ms, MAX_VIBRATE_TIME)));
    }

    public static void vibratePeriodicaly(int ms) {
        vibratePeriodicaly(ms, ms);
    }

    public static void vibratePeriodicaly(int on, int off) {
        Vibration.turns(Math.max(1, Math.min(on, MAX_VIBRATE_TIME)), Math.max(off, MIN_PAUSE_TIME));
    }
}
