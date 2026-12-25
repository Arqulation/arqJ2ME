/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import arq.Sound;

public class Melody {
    private static Melody playing;

    private final Sound sound;

    Melody(Sound sound) {
        this.sound = sound;
    }

    public void play() {
        synchronized (Melody.class) {
            stop();
            playing = this;
            sound.seek(0);
            sound.start(1);
        }
    }

    public static void stop() {
        synchronized (Melody.class) {
            if (playing != null) {
                playing.sound.stop();
                playing = null;
            }
        }
    }
}
