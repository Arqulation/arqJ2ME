/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.sound;

public interface SoundListener {
    void soundStateChanged(Sound sound, int event);
}
