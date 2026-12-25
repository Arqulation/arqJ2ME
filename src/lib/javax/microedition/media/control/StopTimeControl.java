/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media.control;

import javax.microedition.media.Control;

public interface StopTimeControl extends Control {
    long RESET = Long.MAX_VALUE;

    void setStopTime(long time);

    long getStopTime();
}
