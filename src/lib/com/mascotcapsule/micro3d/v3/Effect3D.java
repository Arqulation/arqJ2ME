/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

public class Effect3D {
    public static final int NORMAL_SHADING = 0;
    public static final int TOON_SHADING = 1;

    private Light light;
    private int shading;
    private boolean transparent = true;
    private Texture sphere;
    private int threshold;
    private int high;
    private int low;

    public Effect3D() {
    }

    public Effect3D(Light light, int shading, boolean isEnableTrans, Texture tex) {
        this.light = light;
        setShadingType(shading);
        transparent = isEnableTrans;
        setSphereTexture(tex);
    }

    public final Light getLight() {
        return light;
    }

    public final void setLight(Light light) {
        this.light = light;
    }

    public final int getShading() {
        return shading;
    }

    public final void setShading(int shading) {
        setShadingType(shading);
    }

    public final int getShadingType() {
        return shading;
    }

    public final void setShadingType(int shading) {
        if ((shading & ~1) != 0) {
            throw new IllegalArgumentException();
        }
        this.shading = shading;
    }

    public final int getThreshold() {
        return threshold;
    }

    public final int getToonThreshold() {
        return threshold;
    }

    public final int getThresholdHigh() {
        return high;
    }

    public final int getToonHigh() {
        return high;
    }

    public final int getThresholdLow() {
        return low;
    }

    public final int getToonLow() {
        return low;
    }

    public final void setThreshold(int threshold, int high, int low) {
        setToonParams(threshold, high, low);
    }

    public final void setToonParams(int threshold, int high, int low) {
        if (((threshold | high | low) & ~255) != 0) {
            throw new IllegalArgumentException();
        }
        this.threshold = threshold;
        this.high = high;
        this.low = low;
    }

    public final boolean isSemiTransparentEnabled() {
        return transparent;
    }

    public final boolean isTransparency() {
        return transparent;
    }

    public final void setSemiTransparentEnabled(boolean isEnable) {
        transparent = isEnable;
    }

    public final void setTransparency(boolean isEnable) {
        transparent = isEnable;
    }

    public final Texture getSphereMap() {
        return sphere;
    }

    public final Texture getSphereTexture() {
        return sphere;
    }

    public final void setSphereMap(Texture tex) {
        setSphereTexture(tex);
    }

    public final void setSphereTexture(Texture tex) {
        if (tex != null && tex.model) {
            throw new IllegalArgumentException();
        }
        sphere = tex;
    }
}
