/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Material extends Object3D {
    public static final int AMBIENT = 1024;
    public static final int DIFFUSE = 2048;
    public static final int EMISSIVE = 4096;
    public static final int SPECULAR = 8192;

    int ambient = 0x333333;
    int diffuse = 0xFFCCCCCC;
    int emissive;
    int specular;
    float shininess;
    boolean tracking;

    public Material() {
    }

    Object3D fresh() {
        Material m = new Material();
        m.ambient = ambient;
        m.diffuse = diffuse;
        m.emissive = emissive;
        m.specular = specular;
        m.shininess = shininess;
        m.tracking = tracking;
        return m;
    }

    boolean animates(int property) {
        return property == AnimationTrack.ALPHA || property == AnimationTrack.AMBIENT_COLOR || property == AnimationTrack.DIFFUSE_COLOR
            || property == AnimationTrack.EMISSIVE_COLOR || property == AnimationTrack.SPECULAR_COLOR || property == AnimationTrack.SHININESS;
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.ALPHA) {
            diffuse = alpha(v[0], diffuse);
        } else if (property == AnimationTrack.AMBIENT_COLOR) {
            ambient = color(v, ambient);
        } else if (property == AnimationTrack.DIFFUSE_COLOR) {
            diffuse = color(v, diffuse);
        } else if (property == AnimationTrack.EMISSIVE_COLOR) {
            emissive = color(v, emissive);
        } else if (property == AnimationTrack.SPECULAR_COLOR) {
            specular = color(v, specular);
        } else {
            shininess = clamp(v[0], 0, 128);
        }
    }

    public void setColor(int target, int argb) {
        check(target != 0 && (target & ~(AMBIENT | DIFFUSE | EMISSIVE | SPECULAR)) == 0);
        if ((target & AMBIENT) != 0) {
            ambient = argb & 0xFFFFFF;
        }
        if ((target & DIFFUSE) != 0) {
            diffuse = argb;
        }
        if ((target & EMISSIVE) != 0) {
            emissive = argb & 0xFFFFFF;
        }
        if ((target & SPECULAR) != 0) {
            specular = argb & 0xFFFFFF;
        }
    }

    public int getColor(int target) {
        check(target == AMBIENT || target == DIFFUSE || target == EMISSIVE || target == SPECULAR);
        return target == AMBIENT ? ambient : target == DIFFUSE ? diffuse : target == EMISSIVE ? emissive : specular;
    }

    public void setShininess(float shininess) {
        check(shininess >= 0 && shininess <= 128);
        this.shininess = shininess;
    }

    public float getShininess() {
        return shininess;
    }

    public void setVertexColorTrackingEnable(boolean on) {
        tracking = on;
    }

    public boolean isVertexColorTrackingEnabled() {
        return tracking;
    }
}
