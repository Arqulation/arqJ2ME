/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class Transform {
    final float[] m = new float[16];

    public Transform() {
        setIdentity();
    }

    public Transform(Transform from) {
        set(from);
    }

    static void identity(float[] m) {
        for (int i = 0; i < 16; i++) {
            m[i] = i % 5 == 0 ? 1 : 0;
        }
    }

    public void setIdentity() {
        identity(m);
    }

    public void set(Transform from) {
        System.arraycopy(from.m, 0, m, 0, 16);
    }

    public void set(float[] from) {
        Object3D.check(from.length >= 16);
        System.arraycopy(from, 0, m, 0, 16);
    }

    public void get(float[] to) {
        Object3D.check(to.length >= 16);
        System.arraycopy(m, 0, to, 0, 16);
    }

    public void invert() {
        if (!Render.invert(m, m)) {
            throw new ArithmeticException();
        }
    }

    public void transpose() {
        for (int i = 0; i < 4; i++) {
            for (int j = 0; j < i; j++) {
                float v = m[i * 4 + j];
                m[i * 4 + j] = m[j * 4 + i];
                m[j * 4 + i] = v;
            }
        }
    }

    public void postMultiply(Transform by) {
        Render.multiply(m, m, by.m);
    }

    public void postScale(float x, float y, float z) {
        for (int i = 0; i < 16; i += 4) {
            m[i] *= x;
            m[i + 1] *= y;
            m[i + 2] *= z;
        }
    }

    private void postParts(float x, float y, float z, float[] q) {
        float[] by = new float[16];
        Render.compose(by, new float[] { x, y, z, 1, 1, 1, q[0], q[1], q[2], q[3] }, null);
        Render.multiply(m, m, by);
    }

    public void postRotate(float angle, float x, float y, float z) {
        postParts(0, 0, 0, Transformable.quaternion(angle, x, y, z));
    }

    public void postRotateQuat(float x, float y, float z, float w) {
        float size = (float) Math.sqrt(x * x + y * y + z * z + w * w);
        Object3D.check(size > 0);
        postParts(0, 0, 0, new float[] { x / size, y / size, z / size, w / size });
    }

    public void postTranslate(float x, float y, float z) {
        for (int i = 0; i < 16; i += 4) {
            m[i + 3] += m[i] * x + m[i + 1] * y + m[i + 2] * z;
        }
    }

    public void transform(VertexArray in, float[] out, boolean w) {
        Object3D.check(in.parts != 4 && out.length >= in.count * 4);
        for (int i = 0, at = 0; i < in.count; i++, at += in.parts) {
            out[i * 4] = in.values[at];
            out[i * 4 + 1] = in.values[at + 1];
            out[i * 4 + 2] = in.parts > 2 ? in.values[at + 2] : 0;
            out[i * 4 + 3] = w ? 1 : 0;
        }
        if (out.length == in.count * 4) {
            Render.transform(m, out);
        } else {
            float[] some = new float[in.count * 4];
            System.arraycopy(out, 0, some, 0, some.length);
            Render.transform(m, some);
            System.arraycopy(some, 0, out, 0, some.length);
        }
    }

    public void transform(float[] vectors) {
        Object3D.check(vectors.length % 4 == 0);
        Render.transform(m, vectors);
    }
}
