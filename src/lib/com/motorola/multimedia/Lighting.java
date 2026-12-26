/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.motorola.multimedia;

import arq.Phone;

public class Lighting {
    public static void backlightOn() {
        Phone.light(100);
    }

    public static void backlightOff() {
        Phone.light(0);
    }
}
