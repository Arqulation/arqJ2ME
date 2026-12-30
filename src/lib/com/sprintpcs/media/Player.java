/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

import arq.Sound;

// (One thing at a time)
public class Player {
    private static Sound first;
    private static Sound second;        // a DualTone's
    private static Object playing;
    private static int left;            // times, or -1 without end
    private static PlayerListener listener;

    private static final Sound.Listener ENDED = new Sound.Listener() {
        public void soundEnded(boolean again) {
            if (!again) {
                ended();
            }
        }
    };

    private Player() {
    }

    static Sound heard(DualTone.Row row) {
        return row.sound(ENDED);
    }

    static Sound heard(byte[] data) {
        Sound s = data == null ? null : Sound.read(data, Sound.ANY, ENDED);
        return s == null ? Sound.silence(1000, ENDED) : s;
    }

    public static void addPlayerListener(PlayerListener l) {
        listener = l;
    }

    private static void tell(int event, Object what) {
        PlayerListener l = listener;
        if (l != null && what != null) {
            l.playerUpdate(event, what);
        }
    }

    private static void ended() {
        Object what;
        synchronized (Player.class) {
            if (first == null || first.playing()) {
                return;     // (another's started since)
            }
            what = playing;
            quiet();
        }
        tell(PlayerListener.END_OF_DATA, what);
    }

    private static Object quiet() {
        Object what = playing;
        if (first != null) {
            first.stop();
        }
        if (second != null) {
            second.stop();
        }
        first = null;
        second = null;
        playing = null;
        return what;
    }

    private static void play(Object what, Sound one, Sound other, int repeat) {
        synchronized (Player.class) {
            quiet();
            playing = what;
            first = one;
            second = other;
            left = repeat < 0 ? -1 : repeat + 1;
            one.seek(0);
            one.start(left);
            if (other != null) {
                other.seek(0);
                other.start(left);
            }
        }
        tell(PlayerListener.STARTED, what);
    }

    // repeat more times after the first, without end when it's -1
    public static void play(Clip clip, int repeat) {
        play(clip, clip.sound, null, repeat);
    }

    public static void play(DualTone tone, int repeat) {
        play(tone, tone.first, tone.second, repeat);
    }

    public static void playBackground(Clip clip, int repeat) {
        play(clip, repeat);
    }

    public static void stop() {
        Object what;
        synchronized (Player.class) {
            what = quiet();
        }
        tell(PlayerListener.STOPPED, what);
    }

    public static void pause() {
        Object what;
        synchronized (Player.class) {
            what = playing;
            if (first != null) {
                first.stop();
            }
            if (second != null) {
                second.stop();
            }
        }
        tell(PlayerListener.PAUSED, what);
    }

    public static void resume() {
        Object what;
        synchronized (Player.class) {
            what = playing;
            if (first != null) {
                first.start(left);
            }
            if (second != null) {
                second.start(left);
            }
        }
        tell(PlayerListener.RESUME, what);
    }
}
