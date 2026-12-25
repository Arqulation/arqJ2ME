/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

public class Player {
    private static Clip playing;

    private Player() {
    }

    // repeat more times after the first, without end when it's -1
    public static synchronized void play(Clip clip, int repeat) {
        stop();
        playing = clip;
        clip.sound.seek(0);
        clip.sound.start(repeat < 0 ? -1 : repeat + 1);
    }

    public static synchronized void stop() {
        if (playing != null) {
            playing.sound.stop();
            playing = null;
        }
    }
}
