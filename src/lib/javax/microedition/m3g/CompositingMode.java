/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class CompositingMode extends Object3D {
    public static final int ALPHA = 64;
    public static final int ALPHA_ADD = 65;
    public static final int MODULATE = 66;
    public static final int MODULATE_X2 = 67;
    public static final int REPLACE = 68;

    int blending = REPLACE;
    float threshold;
    boolean alphaWrite = true;
    boolean colorWrite = true;
    boolean depthWrite = true;
    boolean depthTest = true;
    float offsetFactor;
    float offsetUnits;

    public CompositingMode() {
    }

    Object3D fresh() {
        CompositingMode c = new CompositingMode();
        c.blending = blending;
        c.threshold = threshold;
        c.alphaWrite = alphaWrite;
        c.colorWrite = colorWrite;
        c.depthWrite = depthWrite;
        c.depthTest = depthTest;
        c.offsetFactor = offsetFactor;
        c.offsetUnits = offsetUnits;
        return c;
    }

    public void setBlending(int mode) {
        check(mode >= ALPHA && mode <= REPLACE);
        blending = mode;
    }

    public int getBlending() {
        return blending;
    }

    public void setAlphaThreshold(float threshold) {
        check(threshold >= 0 && threshold <= 1);
        this.threshold = threshold;
    }

    public float getAlphaThreshold() {
        return threshold;
    }

    public void setAlphaWriteEnable(boolean on) {
        alphaWrite = on;
    }

    public boolean isAlphaWriteEnabled() {
        return alphaWrite;
    }

    public void setColorWriteEnable(boolean on) {
        colorWrite = on;
    }

    public boolean isColorWriteEnabled() {
        return colorWrite;
    }

    public void setDepthWriteEnable(boolean on) {
        depthWrite = on;
    }

    public boolean isDepthWriteEnabled() {
        return depthWrite;
    }

    public void setDepthTestEnable(boolean on) {
        depthTest = on;
    }

    public boolean isDepthTestEnabled() {
        return depthTest;
    }

    public void setDepthOffset(float factor, float units) {
        offsetFactor = factor;
        offsetUnits = units;
    }

    public float getDepthOffsetFactor() {
        return offsetFactor;
    }

    public float getDepthOffsetUnits() {
        return offsetUnits;
    }
}
