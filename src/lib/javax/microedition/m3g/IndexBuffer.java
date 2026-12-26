/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public abstract class IndexBuffer extends Object3D {
    int[] indices;       // the strips, one after another
    int[] lengths;
    private int most = -1;

    IndexBuffer() {
    }

    // Whether there's a vertex for each
    void check(int vertices) {
        if (most < 0) {
            for (int i = 0; i < indices.length; i++) {
                most = Math.max(most, indices[i]);
            }
        }
        if (most >= vertices) {
            throw new IllegalStateException();
        }
    }

    public int getIndexCount() {
        int n = 0;
        for (int i = 0; i < lengths.length; i++) {
            n += (lengths[i] - 2) * 3;
        }
        return n;
    }

    public void getIndices(int[] to) {
        check(to.length >= getIndexCount());
        for (int i = 0, from = 0, at = 0; i < lengths.length; i++) {
            for (int j = 0; j < lengths[i] - 2; j++) {
                to[at++] = indices[from + j + (j & 1)];
                to[at++] = indices[from + j + 1 - (j & 1)];
                to[at++] = indices[from + j + 2];
            }
            from += lengths[i];
        }
    }
}
