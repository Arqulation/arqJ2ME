/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp;

import arq.Phone;

public class MIDlet {
    public MIDlet() {
    }

    public static void notifyDestroyed() {
        System.exit(0);
    }

    public static void notifyPaused() {
    }

    public static String getAppProperty(String key) {
        return Phone.attribute(key);
    }

    public static final boolean platformRequest(String locator) {
        return false;
    }

    // (Not in Siemens' documents: what another program started it with)
    public static String[] getCommandLine() {
        return new String[0];
    }

    public static String[] getSupportedProtocols() {
        return new String[0];
    }
}
