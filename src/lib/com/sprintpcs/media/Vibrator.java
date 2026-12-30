/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

public class Vibrator {
    public static void vibrate(int ms) {
        arq.Phone.vibrate(ms < 0 ? 0 : ms);
    }
}
