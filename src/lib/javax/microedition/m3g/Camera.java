/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Camera extends Node {
    public static final int GENERIC = 48;
    public static final int PARALLEL = 49;
    public static final int PERSPECTIVE = 50;

    private int kind = GENERIC;
    private float fovy;
    private float aspect;
    private float near;
    private float far;
    private final Transform generic = new Transform();

    public Camera() {
    }

    Object3D fresh() {
        Camera c = new Camera();
        c.kind = kind;
        c.fovy = fovy;
        c.aspect = aspect;
        c.near = near;
        c.far = far;
        c.generic.set(generic);
        return c;
    }

    boolean animates(int property) {
        return property == AnimationTrack.FAR_DISTANCE || property == AnimationTrack.FIELD_OF_VIEW || property == AnimationTrack.NEAR_DISTANCE
            || super.animates(property);
    }

    void animated(int property, float[] v) {
        boolean deep = kind == PERSPECTIVE;
        if (property == AnimationTrack.FAR_DISTANCE) {
            far = deep ? Math.max(v[0], Float.MIN_VALUE) : v[0];
        } else if (property == AnimationTrack.NEAR_DISTANCE) {
            near = deep ? Math.max(v[0], Float.MIN_VALUE) : v[0];
        } else if (property == AnimationTrack.FIELD_OF_VIEW) {
            fovy = clamp(v[0], 0.001f, deep ? 179.999f : Float.MAX_VALUE);
        } else {
            super.animated(property, v);
        }
    }

    // Whether there's any room between its planes
    boolean deep() {
        return kind == GENERIC || near != far;
    }

    private void set(int kind, float fovy, float aspect, float near, float far) {
        this.kind = kind;
        this.fovy = fovy;
        this.aspect = aspect;
        this.near = near;
        this.far = far;
    }

    public void setParallel(float fovy, float aspect, float near, float far) {
        check(fovy > 0 && aspect > 0);
        set(PARALLEL, fovy, aspect, near, far);
    }

    public void setPerspective(float fovy, float aspect, float near, float far) {
        check(fovy > 0 && fovy < 180 && aspect > 0 && near > 0 && far > 0);
        set(PERSPECTIVE, fovy, aspect, near, far);
    }

    public void setGeneric(Transform t) {
        generic.set(t);
        kind = GENERIC;
    }

    public int getProjection(Transform t) {
        if (t == null) {
            return kind;
        }
        if (kind == GENERIC) {
            t.set(generic);
            return kind;
        }
        float depth = far - near;
        if (depth == 0) {
            throw new ArithmeticException();
        }
        float[] m = t.m;
        for (int i = 0; i < 16; i++) {
            m[i] = 0;
        }
        if (kind == PARALLEL) {
            m[0] = 2 / (aspect * fovy);
            m[5] = 2 / fovy;
            m[10] = -2 / depth;
            m[11] = -(near + far) / depth;
            m[15] = 1;
        } else {
            float h = (float) Math.tan(fovy * (Math.PI / 360));
            m[0] = 1 / (aspect * h);
            m[5] = 1 / h;
            m[10] = -(near + far) / depth;
            m[11] = -2 * near * far / depth;
            m[14] = -1;
        }
        return kind;
    }

    public int getProjection(float[] to) {
        if (to != null && kind != GENERIC) {
            check(to.length >= 4);
            to[0] = fovy;
            to[1] = aspect;
            to[2] = near;
            to[3] = far;
        }
        return kind;
    }
}
