/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public abstract class Transformable extends Object3D {
    // Translation, scale and orientation, as Render.compose has them
    float[] parts = { 0, 0, 0, 1, 1, 1, 0, 0, 0, 1 };
    float[] matrix;   // null for none

    Transformable() {
    }

    Object3D copy() {
        Transformable t = (Transformable) super.copy();
        System.arraycopy(parts, 0, t.parts, 0, 10);
        if (matrix != null) {
            t.matrix = new float[16];
            System.arraycopy(matrix, 0, t.matrix, 0, 16);
        }
        return t;
    }

    boolean plain() {
        return matrix == null && parts[0] == 0 && parts[1] == 0 && parts[2] == 0 && parts[3] == 1 && parts[4] == 1 && parts[5] == 1 && parts[9] == 1;
    }

    void composite(float[] m) {
        Render.compose(m, parts, matrix);
    }

    boolean animates(int property) {
        return property == AnimationTrack.ORIENTATION || property == AnimationTrack.SCALE || property == AnimationTrack.TRANSLATION;
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.ORIENTATION) {
            turned(v[0], v[1], v[2], v[3]);
        } else if (property == AnimationTrack.SCALE) {
            setScale(v[0], v[v.length > 1 ? 1 : 0], v[v.length > 1 ? 2 : 0]);
        } else {
            setTranslation(v[0], v[1], v[2]);
        }
    }

    static float[] quaternion(float angle, float x, float y, float z) {
        float size = (float) Math.sqrt(x * x + y * y + z * z);
        if (size == 0) {
            check(angle == 0);
            return new float[] { 0, 0, 0, 1 };
        }
        double half = angle * (Math.PI / 360);
        float sine = (float) Math.sin(half) / size;
        return new float[] { x * sine, y * sine, z * sine, (float) Math.cos(half) };
    }

    void turned(float x, float y, float z, float w) {
        float size = (float) Math.sqrt(x * x + y * y + z * z + w * w);
        parts[6] = size > 0 ? x / size : 0;
        parts[7] = size > 0 ? y / size : 0;
        parts[8] = size > 0 ? z / size : 0;
        parts[9] = size > 0 ? w / size : 1;
    }

    // a then b's turn, as matrices multiply
    void turned(float[] a, int i, float[] b, int j) {
        turned(a[i + 3] * b[j] + a[i] * b[j + 3] + a[i + 1] * b[j + 2] - a[i + 2] * b[j + 1],
            a[i + 3] * b[j + 1] + a[i + 1] * b[j + 3] + a[i + 2] * b[j] - a[i] * b[j + 2],
            a[i + 3] * b[j + 2] + a[i + 2] * b[j + 3] + a[i] * b[j + 1] - a[i + 1] * b[j],
            a[i + 3] * b[j + 3] - a[i] * b[j] - a[i + 1] * b[j + 1] - a[i + 2] * b[j + 2]);
    }

    public void setOrientation(float angle, float x, float y, float z) {
        System.arraycopy(quaternion(angle, x, y, z), 0, parts, 6, 4);
    }

    public void preRotate(float angle, float x, float y, float z) {
        turned(quaternion(angle, x, y, z), 0, parts, 6);
    }

    public void postRotate(float angle, float x, float y, float z) {
        turned(parts, 6, quaternion(angle, x, y, z), 0);
    }

    public void getOrientation(float[] to) {
        check(to.length >= 4);
        float x = parts[6];
        float y = parts[7];
        float z = parts[8];
        float size = (float) Math.sqrt(x * x + y * y + z * z);
        to[0] = (float) (Render.atan2(size, parts[9]) * (360 / Math.PI));
        to[1] = size > 0 ? x / size : 0;
        to[2] = size > 0 ? y / size : 0;
        to[3] = size > 0 ? z / size : 1;
    }

    public void setScale(float x, float y, float z) {
        parts[3] = x;
        parts[4] = y;
        parts[5] = z;
    }

    public void scale(float x, float y, float z) {
        setScale(parts[3] * x, parts[4] * y, parts[5] * z);
    }

    public void getScale(float[] to) {
        check(to.length >= 3);
        System.arraycopy(parts, 3, to, 0, 3);
    }

    public void setTranslation(float x, float y, float z) {
        parts[0] = x;
        parts[1] = y;
        parts[2] = z;
    }

    public void translate(float x, float y, float z) {
        setTranslation(parts[0] + x, parts[1] + y, parts[2] + z);
    }

    public void getTranslation(float[] to) {
        check(to.length >= 3);
        System.arraycopy(parts, 0, to, 0, 3);
    }

    public void setTransform(Transform t) {
        if (t == null) {
            matrix = null;
            return;
        }
        check(!(this instanceof Node) || t.m[12] == 0 && t.m[13] == 0 && t.m[14] == 0 && t.m[15] == 1);
        if (matrix == null) {
            matrix = new float[16];
        }
        t.get(matrix);
    }

    public void getTransform(Transform t) {
        if (matrix == null) {
            t.setIdentity();
        } else {
            t.set(matrix);
        }
    }

    public void getCompositeTransform(Transform t) {
        composite(t.m);
    }
}
