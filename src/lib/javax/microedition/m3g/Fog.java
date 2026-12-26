/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Fog extends Object3D {
    public static final int EXPONENTIAL = 80;
    public static final int LINEAR = 81;

    int mode = LINEAR;
    int color;
    float near;
    float far = 1;
    float density = 1;

    public Fog() {
    }

    Object3D fresh() {
        Fog f = new Fog();
        f.mode = mode;
        f.color = color;
        f.near = near;
        f.far = far;
        f.density = density;
        return f;
    }

    boolean animates(int property) {
        return property == AnimationTrack.COLOR || property == AnimationTrack.DENSITY || property == AnimationTrack.FAR_DISTANCE
            || property == AnimationTrack.NEAR_DISTANCE;
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.COLOR) {
            color = color(v, 0);
        } else if (property == AnimationTrack.DENSITY) {
            density = Math.max(v[0], 0);
        } else if (property == AnimationTrack.FAR_DISTANCE) {
            far = v[0];
        } else {
            near = v[0];
        }
    }

    public void setMode(int mode) {
        check(mode == EXPONENTIAL || mode == LINEAR);
        this.mode = mode;
    }

    public int getMode() {
        return mode;
    }

    public void setLinear(float near, float far) {
        this.near = near;
        this.far = far;
    }

    public float getNearDistance() {
        return near;
    }

    public float getFarDistance() {
        return far;
    }

    public void setDensity(float density) {
        check(density >= 0);
        this.density = density;
    }

    public float getDensity() {
        return density;
    }

    public void setColor(int rgb) {
        color = rgb & 0xFFFFFF;
    }

    public int getColor() {
        return color;
    }
}
