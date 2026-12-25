/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.gsm;

import com.siemens.mp.NotAllowedException;
import java.io.IOException;

public class SMS {
    private SMS() {
    }

    public static int send(String number, byte[] data) throws IOException, NotAllowedException {
        throw new IOException();
    }

    public static int send(String number, String data) throws IOException, NotAllowedException {
        throw new IOException();
    }
}
