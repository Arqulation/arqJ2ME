/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media.control;

public interface TempoControl extends RateControl {
    int setTempo(int millitempo);

    int getTempo();
}
