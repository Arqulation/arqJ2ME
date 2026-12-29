/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.midi;

import arq.Resource;
import arq.Sound;
import java.io.IOException;

// What a game does with it is all that's known of it: files by their name, and single notes for effects
public class MidiPlayer {
    private static Sound heard;     // one at a time

    private static synchronized void hear(Sound next, int loops) {
        if (heard != null) {
            heard.stop();
        }
        heard = next;
        if (next != null) {
            next.start(loops);
        }
    }

    public static void play(String name, int loops) {
        try {
            hear(Sound.readOrSilence(Resource.whole(name)), loops < 0 ? -1 : loops == 0 ? 1 : loops);
        } catch (IOException e) {
            hear(null, 0);
        }
    }

    private static byte within(int value) {
        return (byte) (value < 0 ? 0 : value > 127 ? 127 : value);
    }

    // (That the second is how long is a guess, in hundredths of a second here; the last is 0 to 15, for what isn't known)
    public static void playEffect(int note, int length, int loud, int instrument, int other) {
        int ticks = (length < 1 ? 1 : length > 500 ? 500 : length) * 20;    // of half a ms
        hear(Sound.readOrSilence(new byte[] {
            'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 1000 >> 8, (byte) 1000, 'M', 'T', 'r', 'k', 0, 0, 0, 16,
            0, (byte) 0xC0, within(instrument), 0, (byte) 0x90, within(note), within(loud),
            (byte) (ticks >> 7 | 0x80), (byte) (ticks & 127), (byte) 0x80, within(note), 0, 0, (byte) 0xFF, 0x2F, 0,
        }), 1);
    }

    public static void stop() {
        hear(null, 0);
    }
}
