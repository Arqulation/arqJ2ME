/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Sound;

public class AlertType {
    public static final AlertType INFO = new AlertType(1);
    public static final AlertType WARNING = new AlertType(2);
    public static final AlertType ERROR = new AlertType(3);
    public static final AlertType ALARM = new AlertType(4);
    public static final AlertType CONFIRMATION = new AlertType(5);

    private final int kind;

    protected AlertType() {
        this(0);
    }

    private AlertType(int kind) {
        this.kind = kind;
    }

    public boolean playSound(Display display) {
        if (display == null) {
            throw new NullPointerException();
        }
        Sound.tone(kind == 3 ? 440 : kind == 4 ? 1568 : 988, kind == 4 ? 600 : 180, null).start(1);
        return true;
    }
}
