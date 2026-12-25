/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.media;

import arq.Resource;
import arq.Sound;
import java.io.IOException;

// (From what games do with it: Sprint's documents aren't at hand)
public class Clip {
    final Sound sound;
    final int vibration;

    public Clip(String locator, String type, int priority, int vibration) {
        Sound read;
        try {
            read = Sound.readOrSilence(Resource.whole(locator.startsWith("resource:") ? locator.substring(9) : locator));
        } catch (IOException e) {
            read = Sound.silence(1000, null);
        }
        sound = read;
        this.vibration = vibration;
    }

    public Clip(byte[] data, String type, int priority, int vibration) {
        sound = Sound.readOrSilence(data);
        this.vibration = vibration;
    }
}
