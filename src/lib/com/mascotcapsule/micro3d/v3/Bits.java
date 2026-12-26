/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;

// Numbers of any number of bits, the lowest first, as models are kept in
final class Bits {
    final byte[] data;
    int at;                // in bytes, and the bits of them already taken
    private int bit;

    Bits(byte[] data, int at) {
        this.data = data;
        this.at = at;
    }

    static byte[] read(String name) throws IOException {
        InputStream in = name.getClass().getResourceAsStream(name.startsWith("/") ? name : "/" + name);
        if (in == null) {
            throw new IOException(name);
        }
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] part = new byte[1024];
        for (int n; (n = in.read(part)) > 0;) {
            out.write(part, 0, n);
        }
        in.close();
        return out.toByteArray();
    }

    int take(int n) {
        int v = 0;
        for (int have = 0; have < n;) {
            int k = Math.min(8 - bit, n - have);
            v |= ((data[at] & 255) >> bit & (1 << k) - 1) << have;
            have += k;
            bit += k;
            at += bit >> 3;
            bit &= 7;
        }
        return v;
    }

    int signed(int n) {
        return take(n) << 32 - n >> 32 - n;
    }

    void toByte() {
        at += bit > 0 ? 1 : 0;
        bit = 0;
    }

    int half() {
        at += 2;
        return data[at - 2] & 255 | (data[at - 1] & 255) << 8;
    }

    int word() {
        return half() | half() << 16;
    }

    static RuntimeException bad(byte[] b) {
        String is = "";
        for (int i = 0; i < 4 && i < b.length; i++) {
            is += " " + (b[i] & 255);
        }
        return new RuntimeException("not Mascot Capsule's, or damaged:" + is);
    }
}
