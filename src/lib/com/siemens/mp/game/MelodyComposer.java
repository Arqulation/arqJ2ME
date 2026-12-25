/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import arq.Sound;

public class MelodyComposer {
    public static final int TONE_C0 = 0;
    public static final int TONE_CIS0 = 1;
    public static final int TONE_D0 = 2;
    public static final int TONE_DIS0 = 3;
    public static final int TONE_E0 = 4;
    public static final int TONE_F0 = 5;
    public static final int TONE_FIS0 = 6;
    public static final int TONE_G0 = 7;
    public static final int TONE_GIS0 = 8;
    public static final int TONE_A0 = 9;
    public static final int TONE_AIS0 = 10;
    public static final int TONE_H0 = 11;
    public static final int TONE_C1 = 12;
    public static final int TONE_CIS1 = 13;
    public static final int TONE_D1 = 14;
    public static final int TONE_DIS1 = 15;
    public static final int TONE_E1 = 16;
    public static final int TONE_F1 = 17;
    public static final int TONE_FIS1 = 18;
    public static final int TONE_G1 = 19;
    public static final int TONE_GIS1 = 20;
    public static final int TONE_A1 = 21;
    public static final int TONE_AIS1 = 22;
    public static final int TONE_H1 = 23;
    public static final int TONE_C2 = 24;
    public static final int TONE_CIS2 = 25;
    public static final int TONE_D2 = 26;
    public static final int TONE_DIS2 = 27;
    public static final int TONE_E2 = 28;
    public static final int TONE_F2 = 29;
    public static final int TONE_FIS2 = 30;
    public static final int TONE_G2 = 31;
    public static final int TONE_GIS2 = 32;
    public static final int TONE_A2 = 33;
    public static final int TONE_AIS2 = 34;
    public static final int TONE_H2 = 35;
    public static final int TONE_C3 = 36;
    public static final int TONE_CIS3 = 37;
    public static final int TONE_D3 = 38;
    public static final int TONE_DIS3 = 39;
    public static final int TONE_E3 = 40;
    public static final int TONE_F3 = 41;
    public static final int TONE_FIS3 = 42;
    public static final int TONE_G3 = 43;
    public static final int TONE_GIS3 = 44;
    public static final int TONE_A3 = 45;
    public static final int TONE_AIS3 = 46;
    public static final int TONE_H3 = 47;
    public static final int TONE_C4 = 48;
    public static final int TONE_CIS4 = 49;
    public static final int TONE_D4 = 50;
    public static final int TONE_DIS4 = 51;
    public static final int TONE_E4 = 52;
    public static final int TONE_F4 = 53;
    public static final int TONE_FIS4 = 54;
    public static final int TONE_G4 = 55;
    public static final int TONE_GIS4 = 56;
    public static final int TONE_A4 = 57;
    public static final int TONE_PAUSE = 58;
    public static final int NO_TONE = 59;
    public static final int TONE_STOP = 60;
    public static final int TONE_REPEAT = 61;
    public static final int TONE_REPEV = 62;
    public static final int TONE_REPON = 63;
    public static final int TONE_MARK = 64;
    public static final int TONE_REPEAT_MARK = 65;
    public static final int TONE_REPEV_MARK = 66;
    public static final int TONE_REPON_MARK = 67;
    public static final int TONELENGTH_1_1 = 0;
    public static final int TONELENGTH_1_2 = 1;
    public static final int TONELENGTH_1_4 = 2;
    public static final int TONELENGTH_1_8 = 3;
    public static final int TONELENGTH_1_16 = 4;
    public static final int TONELENGTH_1_32 = 5;
    public static final int TONELENGTH_1_64 = 6;
    public static final int TONELENGTH_DOTTED_1_1 = 7;
    public static final int TONELENGTH_DOTTED_1_2 = 8;
    public static final int TONELENGTH_DOTTED_1_4 = 9;
    public static final int TONELENGTH_DOTTED_1_8 = 10;
    public static final int TONELENGTH_DOTTED_1_16 = 11;
    public static final int TONELENGTH_DOTTED_1_32 = 12;
    public static final int TONELENGTH_DOTTED_1_64 = 13;
    public static final int BPM = 60;

    private static final int MOST = 256;

    private final byte[] notes = new byte[MOST];
    private final byte[] lengths = new byte[MOST];
    private int count;
    private int bpm = BPM;

    public MelodyComposer() {
    }

    public MelodyComposer(int[] notes, int bpm) throws Exception {
        setBPM(bpm);
        for (int i = 0; i + 1 < notes.length; i += 2) {
            appendNote(notes[i], notes[i + 1]);
        }
    }

    public void setBPM(int bpm) {
        if (bpm <= 0) {
            throw new IllegalArgumentException();
        }
        this.bpm = bpm;
    }

    public void appendNote(int note, int length) throws Exception {
        if (note < 0 || note > TONE_REPON_MARK || length < 0 || count == MOST) {
            throw new IllegalArgumentException();
        }
        notes[count] = (byte) note;
        lengths[count++] = (byte) (length > 127 ? 127 : length);
    }

    public int length() {
        return count;
    }

    public static int maxLength() {
        return MOST;
    }

    public void resetMelody() {
        count = 0;
    }

    // The notes up to TONE_STOP. (What the repeats and marks do isn't in Siemens' documents: they're passed over.)
    public Melody getMelody() {
        int[] tones = new int[count * 2];
        int made = 0;
        for (int i = 0; i < count && notes[i] != TONE_STOP; i++) {
            int length = lengths[i];
            if (notes[i] > NO_TONE || length > TONELENGTH_DOTTED_1_64) {
                continue;
            }
            int ms = 240000 / bpm >> length % 7;
            tones[made++] = notes[i] >= TONE_PAUSE ? 0 : Sound.hz(notes[i] + 36);
            tones[made++] = length >= 7 ? ms + ms / 2 : ms;
        }
        return new Melody(Sound.tones(tones, made, null));
    }
}
