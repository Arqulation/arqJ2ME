/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.vodafone.v10.sound;

// (From what games do with it: Vodafone's documents aren't at hand)
public class SoundTrack {
    public static final int NO_DATA = 0;
    public static final int READY = 1;
    public static final int PLAYING = 2;
    public static final int PAUSED = 3;

    private Sound sound;
    private int volume = 100;
    private boolean paused;
    private SoundTrackListener listener;

    SoundTrack() {
    }

    public void setEventListener(SoundTrackListener l) {
        listener = l;
    }

    public synchronized void setSound(Sound s) {
        stop();
        sound = s;
        if (s != null) {
            s.sound.setVolume(volume);
        }
    }

    public Sound getSound() {
        return sound;
    }

    public void removeSound() {
        setSound(null);
    }

    public int getState() {
        return sound == null ? NO_DATA : sound.sound.playing() ? PLAYING : paused ? PAUSED : READY;
    }

    public void play() {
        play(1);
    }

    // loop times, without end when it's 0
    public synchronized void play(int loop) {
        if (sound != null) {
            stop();
            sound.sound.start(loop <= 0 ? -1 : loop);
        }
    }

    public synchronized void stop() {
        paused = false;
        if (sound != null) {
            sound.sound.stop();
            sound.sound.seek(0);
        }
    }

    public synchronized void pause() {
        if (sound != null && sound.sound.playing()) {
            sound.sound.stop();
            paused = true;
        }
    }

    public synchronized void resume() {
        if (sound != null && paused) {
            paused = false;
            sound.sound.start(1);
        }
    }

    public void mute(boolean mute) {
        if (sound != null) {
            sound.sound.setVolume(mute ? 0 : volume);
        }
    }

    public int getVolume() {
        return volume * 127 / 100;
    }

    public void setVolume(int volume) {
        this.volume = volume < 0 ? 0 : volume > 127 ? 100 : volume * 100 / 127;
        if (sound != null) {
            sound.sound.setVolume(this.volume);
        }
    }
}
