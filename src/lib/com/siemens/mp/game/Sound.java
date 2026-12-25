/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

public class Sound {
    public Sound() {
    }

    public static void playTone(int hz, int ms) {
        if (hz > 0 && ms > 0) {
            arq.Sound.tone(hz, ms > 60000 ? 60000 : ms, null).start(1);
        }
    }
}
