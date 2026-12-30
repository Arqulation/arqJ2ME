/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.sprintpcs.util;

public class System {
    // (The browser would go there next)
    public static void setExitURI(String uri) {
    }

    public static void promptMasterVolume() {
    }

    public static String getProtectedProperty(String name) {
        return "sprint.user.mdn".equals(name) ? "0000000000" : null;    // the phone's number
    }

    // (The names and values are those games look for)
    public static String getSystemState(String name) {
        return "sprint.device.formfactor".equals(name) ? "OPEN" : "sprint.device.network".equals(name) ? "1X"
                : "sprint.device.setting.silenceall".equals(name) ? "OFF" : null;
    }

    // (None of what it would tell of ever happens)
    public static void addSystemListener(SystemEventListener listener) {
    }
}
