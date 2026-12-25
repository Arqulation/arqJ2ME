/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import arq.Phone;

public class Light {
    public Light() {
    }

    public static void setLightOn() {
        Phone.light(100);
    }

    public static void setLightOff() {
        Phone.light(0);
    }
}
