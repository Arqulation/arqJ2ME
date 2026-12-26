/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.multimedia;

import arq.Vibration;
import java.util.TimerTask;

// Motorola's vibrator. Its document names the tones (VIBRATE_PULSE and others) but not their numbers, and a program has
// only the numbers, so any is taken and all feel the same.
public class Vibrator extends TimerTask {
    public static final int MAX_VIBRATE_TIME = 300000;
    public static final int MIN_PAUSE_TIME = 2000;

    public void run() {
    }

    public static void setVibrateTone(int tone) {
    }

    public static void vibratorOn() {
        Vibration.once(MAX_VIBRATE_TIME);
    }

    public static void vibratorOff() {
        Vibration.once(0);
    }

    public static void vibrateFor(int ms) {
        if (ms <= 0 || ms > MAX_VIBRATE_TIME) {
            throw new IllegalArgumentException();
        }
        Vibration.once(ms);
    }

    public static void vibratePeriodically(int ms) {
        vibratePeriodically(ms, ms);
    }

    public static void vibratePeriodically(int on, int off) {
        if (on <= 0 || on > MAX_VIBRATE_TIME || off < MIN_PAUSE_TIME) {
            throw new IllegalArgumentException();
        }
        Vibration.turns(on, off);
    }
}
