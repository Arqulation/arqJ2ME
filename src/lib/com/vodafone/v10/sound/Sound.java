/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.vodafone.v10.sound;

import arq.Resource;
import java.io.IOException;

public class Sound {
    final arq.Sound sound;

    public Sound(String name) throws IOException {
        sound = arq.Sound.readOrSilence(Resource.whole(name.startsWith("resource:") ? name.substring(9) : name));
    }

    public Sound(byte[] data) {
        sound = arq.Sound.readOrSilence(data);
    }

    public int getSize() {
        return 0;
    }

    public int getUseTracks() {
        return 1;
    }
}
