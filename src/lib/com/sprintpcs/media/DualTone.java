/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

import arq.Sound;

// Two rows of tones at once: Hz, and the ms each pair lasts
public class DualTone {
    final Sound first;
    final Sound second;

    public DualTone(int[] first, int[] second, int[] ms, int priority, int vibration) {
        this.first = Player.heard(row(first, ms));
        this.second = row(second, ms).sound(null);
    }

    public DualTone(int first, int second, int ms, int priority, int vibration) {
        this(new int[] { first }, new int[] { second }, new int[] { ms }, priority, vibration);
    }

    static final class Row {
        private final int[] tones;

        Row(int[] tones) {
            this.tones = tones;
        }

        Sound sound(Sound.Listener listener) {
            return Sound.tones(tones, tones.length, listener);
        }
    }

    private static Row row(int[] hz, int[] ms) {
        int[] tones = new int[ms.length * 2];
        for (int i = 0; i < ms.length; i++) {
            tones[i * 2] = hz != null && i < hz.length ? hz[i] : 0;
            tones[i * 2 + 1] = ms[i];
        }
        return new Row(tones);
    }
}
