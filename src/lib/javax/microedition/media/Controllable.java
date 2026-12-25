/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media;

public interface Controllable {
    Control[] getControls();

    Control getControl(String type);
}
