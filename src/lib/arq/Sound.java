/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.util.Vector;

// One sound: what plays it (src/phone/sound.c), and where it is
public final class Sound {
    public static final int ANY = 0;
    public static final int TONES = 1;

    public interface Listener {
        // It got to its end, and started again or didn't
        void soundEnded(boolean again);
    }

    private static final Vector PLAYING = new Vector();     // (kept from the collector while they play)

    private final byte[] data;
    private final boolean recorded;
    private final int rate;
    private final int length;         // ms
    private final Listener listener;
    private int number;               // C's, while it plays
    private int from;                 // ms, where it starts next
    private int volume = 100;

    private Sound(byte[] data, int[] about, Listener listener) {
        this.data = data;
        recorded = about[0] != 0;
        rate = about[1];
        length = about[2];
        this.listener = listener;
    }

    // null when it's not a sound the phone can play
    public static Sound read(byte[] file, int kind, Listener listener) {
        int[] about = new int[3];
        byte[] data = read(file, kind, about);
        return data == null ? null : new Sound(data, about, listener);
    }

    // A tone, by its Hz
    public static Sound tone(int hz, int ms, Listener listener) {
        int end = (int) ((long) ms * 900 / 1000);
        byte[] data = new byte[32];
        event(data, 0, 0, 0xc0, 0, 1);
        event(data, 8, 0, hz == 0 ? 0xf2 : 0xf1, hz & 255, hz >> 8 & 255);
        event(data, 16, end, 0xf2, 0, 0);
        event(data, 24, end, 0xff, 0, 0);
        return new Sound(data, new int[] { 0, 900, ms }, listener);
    }

    // One after another: count numbers, each tone's Hz (0 for none) and ms
    public static Sound tones(int[] tones, int count, Listener listener) {
        byte[] data = new byte[count * 4 + 24];
        event(data, 0, 0, 0xc0, 0, 1);
        int ms = 0;
        int at = 8;
        for (int i = 0; i < count; i += 2) {
            int hz = tones[i];
            event(data, at, (int) ((long) ms * 900 / 1000), hz == 0 ? 0xf2 : 0xf1, hz & 255, hz >> 8 & 255);
            ms += tones[i + 1];
            at += 8;
        }
        int end = (int) ((long) ms * 900 / 1000);
        event(data, at, end, 0xf2, 0, 0);
        event(data, at + 8, end, 0xff, 0, 0);
        return new Sound(data, new int[] { 0, 900, ms }, listener);
    }

    // Of a MIDI note
    public static int hz(int note) {
        double hz = 13.75;       // note 9's
        for (int i = 9; i < note; i++) {
            hz *= 1.0594630943592953;
        }
        for (int i = note; i < 9; i++) {
            hz /= 1.0594630943592953;
        }
        return (int) (hz + 0.5);
    }

    // A sound file, or a silent second when the phone can't play it
    public static Sound readOrSilence(byte[] file) {
        Sound s = read(file, ANY, (Listener) null);
        if (s == null) {
            System.out.println("a sound the phone can't play: " + file.length + " bytes");
            s = silence(1000, null);
        }
        return s;
    }

    // Nothing, for so long: in place of a file the phone can't play
    public static Sound silence(int ms, Listener listener) {
        return tone(0, ms, listener);
    }

    private static void event(byte[] data, int at, int time, int status, int a, int b) {
        for (int i = 0; i < 4; i++) {
            data[at + i] = (byte) (time >> 8 * i);
        }
        data[at + 4] = (byte) status;
        data[at + 5] = (byte) a;
        data[at + 6] = (byte) b;
    }

    public int length() {
        return length;
    }

    public void start(int loops) {
        synchronized (PLAYING) {
            if (playing()) {
                return;
            }
            for (int i = PLAYING.size() - 1; i >= 0; i--) {
                if (!((Sound) PLAYING.elementAt(i)).playing()) {
                    PLAYING.removeElementAt(i);
                }
            }
            number = start(data, recorded, rate, from, loops, volume);
            from = 0;
            if (number != 0) {
                PLAYING.addElement(this);
            }
        }
    }

    // It goes on from there when it's started
    public void stop() {
        synchronized (PLAYING) {
            int at = stop(number);
            from = at < 0 ? from : at;
            number = 0;
            PLAYING.removeElement(this);
        }
    }

    public boolean playing() {
        return number != 0 && at(number) >= 0;
    }

    public int at() {
        int at = number == 0 ? -1 : at(number);
        return at < 0 ? from : at;
    }

    public void seek(int ms) {
        from = ms < 0 ? 0 : ms > length ? length : ms;
    }

    public void setVolume(int volume) {
        this.volume = volume;
        volume(number, volume);
    }

    // The phone's events thread: C's sound with that number ended
    public static void ended(int number, boolean again) {
        Sound s = null;
        synchronized (PLAYING) {
            for (int i = 0; i < PLAYING.size() && s == null; i++) {
                Sound one = (Sound) PLAYING.elementAt(i);
                s = one.number == number ? one : null;
            }
            if (s != null && !again) {
                PLAYING.removeElement(s);
                s.number = 0;
            }
        }
        if (s != null && s.listener != null) {
            s.listener.soundEnded(again);
        }
    }

    private static native byte[] read(byte[] file, int kind, int[] about);

    private static native int start(byte[] data, boolean recorded, int rate, int from, int loops, int volume);

    private static native int stop(int number);

    private static native int at(int number);

    private static native void volume(int number, int volume);
}
