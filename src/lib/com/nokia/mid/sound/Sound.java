/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.sound;

import arq.Events;

public class Sound {
    public static final int FORMAT_TONE = 1;
    public static final int FORMAT_WAV = 5;
    public static final int SOUND_PLAYING = 0;
    public static final int SOUND_STOPPED = 1;
    public static final int SOUND_UNINITIALIZED = 3;

    // Its end, and telling the listener
    private final class Teller implements arq.Sound.Listener, Runnable {
        private final int event;

        Teller(int event) {
            this.event = event;
        }

        public void soundEnded(boolean again) {
            if (!again) {
                move(SOUND_STOPPED);
            }
        }

        public void run() {
            SoundListener l = listener;
            if (l != null) {
                l.soundStateChanged(Sound.this, event);
            }
        }
    }

    private arq.Sound sound;
    private int state = SOUND_UNINITIALIZED;
    private int gain = 128;
    private SoundListener listener;

    public Sound(int freq, long duration) {
        init(freq, duration);
    }

    public Sound(byte[] data, int type) {
        init(data, type);
    }

    public static int getConcurrentSoundCount(int type) {
        return 1;
    }

    public static int[] getSupportedFormats() {
        return new int[] { FORMAT_TONE, FORMAT_WAV };
    }

    private void move(int to) {
        if (state != to) {
            state = to;
            if (listener != null) {
                Events.add(new Teller(to));
            }
        }
    }

    public synchronized void init(int freq, long duration) {
        release();
        if (duration <= 0 || freq < 0 || freq > 13288) {
            throw new IllegalArgumentException();
        }
        sound = arq.Sound.tone(freq, duration > 60000 ? 60000 : (int) duration, new Teller(0));
        setGain(gain);
        move(SOUND_STOPPED);
    }

    public synchronized void init(byte[] data, int type) {
        release();
        if (data == null) {
            throw new NullPointerException();
        }
        sound = type != FORMAT_TONE && type != FORMAT_WAV ? null : arq.Sound.read(data, arq.Sound.ANY, new Teller(0));
        // (games make sounds of nothing, to have a Sound before they have one to play)
        if (type != FORMAT_TONE && type != FORMAT_WAV) {
            throw new IllegalArgumentException();
        }
        setGain(gain);
        move(SOUND_STOPPED);
    }

    public int getState() {
        return state;
    }

    public synchronized void play(int loop) {
        if (loop < 0) {
            throw new IllegalArgumentException();
        }
        if (sound != null) {
            sound.stop();
            sound.seek(0);
            sound.start(loop == 0 ? -1 : loop);
            move(SOUND_PLAYING);
        }
    }

    public synchronized void stop() {
        if (sound != null && state == SOUND_PLAYING) {
            sound.stop();
            move(SOUND_STOPPED);
        }
    }

    public synchronized void resume() {
        if (sound != null && state == SOUND_STOPPED) {
            sound.start(1);
            move(SOUND_PLAYING);
        }
    }

    public synchronized void release() {
        if (sound != null) {
            sound.stop();
            sound = null;
        }
        move(SOUND_UNINITIALIZED);
    }

    public void setGain(int gain) {
        this.gain = gain < 0 ? 0 : gain > 255 ? 255 : gain;
        if (sound != null) {
            sound.setVolume(this.gain * 100 / 255);
        }
    }

    public int getGain() {
        return gain;
    }

    public void setSoundListener(SoundListener l) {
        listener = l;
    }
}
