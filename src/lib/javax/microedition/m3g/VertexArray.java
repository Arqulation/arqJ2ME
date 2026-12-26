/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class VertexArray extends Object3D {
    final int count;
    final int parts;
    final int size;
    final short[] values;

    public VertexArray(int count, int parts, int size) {
        check(count >= 1 && count <= 65535 && parts >= 2 && parts <= 4 && (size == 1 || size == 2));
        this.count = count;
        this.parts = parts;
        this.size = size;
        values = new short[count * parts];
    }

    Object3D fresh() {
        VertexArray a = new VertexArray(count, parts, size);
        System.arraycopy(values, 0, a.values, 0, values.length);
        return a;
    }

    float[] floats(float scale, float[] bias) {
        float[] f = new float[values.length];
        Render.mix(f, values, f.length, parts, scale, bias, 1, false);
        return f;
    }

    private void range(int first, int vertices, int length, int size) {
        if (this.size != size) {
            throw new IllegalStateException();
        }
        check(vertices >= 0 && length >= vertices * parts);
        if (first < 0 || first + vertices > count) {
            throw new IndexOutOfBoundsException();
        }
    }

    public void set(int first, int vertices, short[] from) {
        range(first, vertices, from.length, 2);
        System.arraycopy(from, 0, values, first * parts, vertices * parts);
    }

    public void set(int first, int vertices, byte[] from) {
        range(first, vertices, from.length, 1);
        for (int i = 0, at = first * parts, n = vertices * parts; i < n; i++) {
            values[at++] = from[i];
        }
    }

    public int getVertexCount() {
        return count;
    }

    public int getComponentCount() {
        return parts;
    }

    public int getComponentType() {
        return size;
    }

    public void get(int first, int vertices, short[] to) {
        range(first, vertices, to.length, 2);
        System.arraycopy(values, first * parts, to, 0, vertices * parts);
    }

    public void get(int first, int vertices, byte[] to) {
        range(first, vertices, to.length, 1);
        for (int i = 0, at = first * parts, n = vertices * parts; i < n; i++) {
            to[i] = (byte) values[at++];
        }
    }
}
