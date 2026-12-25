/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.samsung.util;

import java.io.IOException;

public class SMS {
    private SMS() {
    }

    public static boolean isSupported() {
        return false;
    }

    // No signal
    public static void send(SM sm) throws IOException {
        throw new IOException();
    }
}
