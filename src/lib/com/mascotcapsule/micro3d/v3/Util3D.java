/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

// Angles have 4096 to a turn. The document has 1024 for a sine of 1, but games count on 4096.
public class Util3D {
    private Util3D() {
    }

    static int rounded(double v) {
        return (int) Math.floor(v + 0.5);
    }

    public static final int sqrt(int p) {
        return (int) Math.sqrt(Math.abs((double) p));
    }

    public static final int sin(int p) {
        return rounded(Math.sin((p & 4095) * (Math.PI / 2048)) * 4096);
    }

    public static final int cos(int p) {
        return sin(p + 1024);
    }
}
