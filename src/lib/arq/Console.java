/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import java.io.OutputStream;

// Where System.out goes: the frontend's log
public final class Console extends OutputStream {
    private final byte[] one = new byte[1];

    public synchronized void write(int b) {
        one[0] = (byte) b;
        write(one, 0, 1);
    }

    public native void write(byte[] bytes, int from, int count);
}
