/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.samsung.util;

import arq.Sound;
import arq.Resource;
import java.io.IOException;
import java.io.InputStream;

public class AudioClip {
    public static final int TYPE_MMF = 1;
    public static final int TYPE_MP3 = 2;
    public static final int TYPE_MIDI = 3;

    private static AudioClip heard;     // one at a time

    private final Sound sound;

    private static void check(int type) {
        if (type < 0 || type > TYPE_MIDI) {   // (games give 0 for a TYPE_MMF)
            throw new IllegalArgumentException();
        }
    }

    public AudioClip(int type, byte[] data, int offset, int length) {
        check(type);
        if (offset < 0 || length < 0 || offset > data.length - length) {
            throw new ArrayIndexOutOfBoundsException();
        }
        byte[] own = new byte[length];
        System.arraycopy(data, offset, own, 0, length);
        sound = Sound.readOrSilence(own);
    }

    public AudioClip(int type, String name) throws IOException {
        check(type);
        sound = Sound.readOrSilence(Resource.whole(name));
    }

    public static boolean isSupported() {
        return true;
    }

    public void play(int loop, int volume) {
        if (volume < 0) {
            throw new IllegalArgumentException();
        }
        synchronized (AudioClip.class) {
            if (heard != null) {
                heard.sound.stop();
            }
            heard = this;
            sound.stop();
            sound.seek(0);
            sound.setVolume(volume > 5 ? 100 : volume * 20);   // (5 is the loudest, and games give 255)
            sound.start(loop == 0 ? 1 : loop < 0 ? -1 : loop);   // (a game gives -1 for music)
        }
    }

    public void stop() {
        sound.stop();
        sound.seek(0);
    }

    public void pause() {
        sound.stop();
    }

    public void resume() {
        sound.start(1);
    }
}
