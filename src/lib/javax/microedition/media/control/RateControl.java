/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media.control;

import javax.microedition.media.Control;

public interface RateControl extends Control {
    int setRate(int millirate);

    int getRate();

    int getMaxRate();

    int getMinRate();
}
