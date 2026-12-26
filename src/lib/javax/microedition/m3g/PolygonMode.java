/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class PolygonMode extends Object3D {
    public static final int CULL_BACK = 160;
    public static final int CULL_FRONT = 161;
    public static final int CULL_NONE = 162;
    public static final int SHADE_FLAT = 164;
    public static final int SHADE_SMOOTH = 165;
    public static final int WINDING_CCW = 168;
    public static final int WINDING_CW = 169;

    int culling = CULL_BACK;
    int shading = SHADE_SMOOTH;
    int winding = WINDING_CCW;
    boolean twoSided;
    boolean local;
    boolean perspective;

    public PolygonMode() {
    }

    Object3D fresh() {
        PolygonMode p = new PolygonMode();
        p.culling = culling;
        p.shading = shading;
        p.winding = winding;
        p.twoSided = twoSided;
        p.local = local;
        p.perspective = perspective;
        return p;
    }

    // As Render.CULL has it
    int cull() {
        return culling == CULL_BACK ? 1 : culling == CULL_FRONT ? 2 : 0;
    }

    public void setCulling(int mode) {
        check(mode >= CULL_BACK && mode <= CULL_NONE);
        culling = mode;
    }

    public int getCulling() {
        return culling;
    }

    public void setWinding(int mode) {
        check(mode == WINDING_CCW || mode == WINDING_CW);
        winding = mode;
    }

    public int getWinding() {
        return winding;
    }

    public void setShading(int mode) {
        check(mode == SHADE_FLAT || mode == SHADE_SMOOTH);
        shading = mode;
    }

    public int getShading() {
        return shading;
    }

    public void setTwoSidedLightingEnable(boolean on) {
        twoSided = on;
    }

    public boolean isTwoSidedLightingEnabled() {
        return twoSided;
    }

    public void setLocalCameraLightingEnable(boolean on) {
        local = on;
    }

    public boolean isLocalCameraLightingEnabled() {
        return local;
    }

    public void setPerspectiveCorrectionEnable(boolean on) {
        perspective = on;
    }

    public boolean isPerspectiveCorrectionEnabled() {
        return perspective;
    }
}
