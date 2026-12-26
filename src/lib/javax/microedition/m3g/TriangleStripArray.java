/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class TriangleStripArray extends IndexBuffer {
    public TriangleStripArray(int first, int[] lengths) {
        int sum = strips(lengths);
        if (first < 0 || first + sum > 65535) {
            throw new IndexOutOfBoundsException();
        }
        indices = new int[sum];
        for (int i = 0; i < sum; i++) {
            indices[i] = first + i;
        }
    }

    public TriangleStripArray(int[] from, int[] lengths) {
        if (from == null) {
            throw new NullPointerException();
        }
        int sum = strips(lengths);
        check(from.length >= sum);
        indices = new int[sum];
        for (int i = 0; i < sum; i++) {
            if (from[i] < 0 || from[i] > 65535) {
                throw new IndexOutOfBoundsException();
            }
            indices[i] = from[i];
        }
    }

    private int strips(int[] from) {
        check(from.length > 0);
        lengths = new int[from.length];
        int sum = 0;
        for (int i = 0; i < from.length; i++) {
            check(from[i] >= 3 && from[i] < 1 << 24);
            lengths[i] = from[i];
            sum += from[i];
        }
        return sum;
    }

    Object3D fresh() {
        return new TriangleStripArray(indices, lengths);
    }
}
