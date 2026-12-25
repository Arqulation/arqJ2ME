/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.vodafone.v10.sound;

public class SoundPlayer {
    private static final SoundPlayer ONE = new SoundPlayer();

    private final SoundTrack[] tracks = new SoundTrack[4];
    private int next;

    private SoundPlayer() {
        for (int i = 0; i < tracks.length; i++) {
            tracks[i] = new SoundTrack();
        }
    }

    public static SoundPlayer getPlayer() {
        return ONE;
    }

    public int getTrackCount() {
        return tracks.length;
    }

    public synchronized SoundTrack getTrack() {
        SoundTrack track = tracks[next];
        next = (next + 1) % tracks.length;
        return track;
    }

    public SoundTrack getTrack(int number) {
        return tracks[number];
    }

    public void kill() {
        for (int i = 0; i < tracks.length; i++) {
            tracks[i].removeSound();
        }
    }
}
