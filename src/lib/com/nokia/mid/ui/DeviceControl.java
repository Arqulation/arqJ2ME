/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.ui;

import arq.Phone;

public class DeviceControl {
    private DeviceControl() {
    }

    public static void setLights(int num, int level) {
        if (num != 0 || level < 0 || level > 100) {
            throw new IllegalArgumentException();
        }
        Phone.light(level);
    }

    public static void flashLights(long duration) {
        if (duration < 0) {
            throw new IllegalArgumentException();
        }
    }

    public static void startVibra(int freq, long duration) {
        if (freq < 0 || freq > 100 || duration < 0) {
            throw new IllegalArgumentException();
        }
        Phone.vibrate(freq == 0 ? 0 : duration > 60000 ? 60000 : (int) duration);
    }

    public static void stopVibra() {
        Phone.vibrate(0);
    }
}
