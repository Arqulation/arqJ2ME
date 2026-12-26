/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Light extends Node {
    public static final int AMBIENT = 128;
    public static final int DIRECTIONAL = 129;
    public static final int OMNI = 130;
    public static final int SPOT = 131;

    int mode = DIRECTIONAL;
    int color = 0xFFFFFF;
    float intensity = 1;
    float constant = 1;
    float linear;
    float quadratic;
    float angle = 45;
    float exponent;

    public Light() {
    }

    Object3D fresh() {
        Light l = new Light();
        l.mode = mode;
        l.color = color;
        l.intensity = intensity;
        l.constant = constant;
        l.linear = linear;
        l.quadratic = quadratic;
        l.angle = angle;
        l.exponent = exponent;
        return l;
    }

    boolean animates(int property) {
        return property == AnimationTrack.COLOR || property == AnimationTrack.INTENSITY || property == AnimationTrack.SPOT_ANGLE
            || property == AnimationTrack.SPOT_EXPONENT || super.animates(property);
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.COLOR) {
            color = color(v, 0);
        } else if (property == AnimationTrack.INTENSITY) {
            intensity = v[0];
        } else if (property == AnimationTrack.SPOT_ANGLE) {
            angle = clamp(v[0], 0, 90);
        } else if (property == AnimationTrack.SPOT_EXPONENT) {
            exponent = clamp(v[0], 0, 128);
        } else {
            super.animated(property, v);
        }
    }

    public void setMode(int mode) {
        check(mode >= AMBIENT && mode <= SPOT);
        this.mode = mode;
    }

    public int getMode() {
        return mode;
    }

    public void setIntensity(float intensity) {
        this.intensity = intensity;
    }

    public float getIntensity() {
        return intensity;
    }

    public void setColor(int rgb) {
        color = rgb & 0xFFFFFF;
    }

    public int getColor() {
        return color;
    }

    public void setSpotAngle(float angle) {
        check(angle >= 0 && angle <= 90);
        this.angle = angle;
    }

    public float getSpotAngle() {
        return angle;
    }

    public void setSpotExponent(float exponent) {
        check(exponent >= 0 && exponent <= 128);
        this.exponent = exponent;
    }

    public float getSpotExponent() {
        return exponent;
    }

    public void setAttenuation(float constant, float linear, float quadratic) {
        check(constant >= 0 && linear >= 0 && quadratic >= 0 && (constant > 0 || linear > 0 || quadratic > 0));
        this.constant = constant;
        this.linear = linear;
        this.quadratic = quadratic;
    }

    public float getConstantAttenuation() {
        return constant;
    }

    public float getLinearAttenuation() {
        return linear;
    }

    public float getQuadraticAttenuation() {
        return quadratic;
    }
}
