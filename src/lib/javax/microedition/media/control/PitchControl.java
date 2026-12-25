/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media.control;

import javax.microedition.media.Control;

public interface PitchControl extends Control {
    int setPitch(int millisemitones);

    int getPitch();

    int getMaxPitch();

    int getMinPitch();
}
