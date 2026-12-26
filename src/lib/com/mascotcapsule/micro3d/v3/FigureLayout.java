/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

public class FigureLayout {
    static final int SCALE = 0;
    static final int SIZE = 1;
    static final int ANGLE = 2;
    static final int NEAR_SIZE = 3;

    private AffineTrans trans;
    AffineTrans[] all;
    private int scaleX;
    private int scaleY;
    private int centerX;
    private int centerY;
    private int width;
    private int height;
    private int kind;
    private int near;
    private int far;
    private int angle;
    private int nearWidth;
    private int nearHeight;

    public FigureLayout() {
        this(null, 512, 512, 0, 0);
    }

    public FigureLayout(AffineTrans trans, int sx, int sy, int cx, int cy) {
        setAffineTrans(trans);
        setScale(sx, sy);
        setCenter(cx, cy);
    }

    public final AffineTrans getAffineTrans() {
        return trans;
    }

    public final void setAffineTrans(AffineTrans trans) {
        if (trans == null) {
            trans = new AffineTrans();
            trans.setIdentity();
        }
        this.trans = trans;
    }

    public final void setAffineTransArray(AffineTrans[] trans) {
        setAffineTrans(trans);
    }

    public final void setAffineTrans(AffineTrans[] trans) {
        for (int i = 0; i < trans.length; i++) {
            if (trans[i] == null) {
                throw new NullPointerException();
            }
        }
        all = trans;
    }

    public final void selectAffineTrans(int idx) {
        if (all == null || idx < 0 || idx >= all.length) {
            throw new IllegalArgumentException();
        }
        trans = all[idx];
    }

    public final int getScaleX() {
        return scaleX;
    }

    public final int getScaleY() {
        return scaleY;
    }

    public final void setScale(int sx, int sy) {
        scaleX = sx;
        scaleY = sy;
        kind = SCALE;
    }

    public final int getParallelWidth() {
        return width;
    }

    public final int getParallelHeight() {
        return height;
    }

    public final void setParallelSize(int w, int h) {
        check(w >= 0 && h >= 0);
        width = w;
        height = h;
        kind = SIZE;
    }

    public final int getCenterX() {
        return centerX;
    }

    public final int getCenterY() {
        return centerY;
    }

    public final void setCenter(int cx, int cy) {
        centerX = cx;
        centerY = cy;
    }

    private static void check(boolean good) {
        if (!good) {
            throw new IllegalArgumentException();
        }
    }

    public final void setPerspective(int zNear, int zFar, int angle) {
        check(zNear < zFar && zNear >= 1 && zFar <= 32767 && angle > 0 && angle < 2048);
        near = zNear;
        far = zFar;
        this.angle = angle;
        kind = ANGLE;
    }

    public final void setPerspective(int zNear, int zFar, int width, int height) {
        check(zNear < zFar && zNear >= 1 && zFar <= 32767 && width >= 0 && height >= 0);
        near = zNear;
        far = zFar;
        nearWidth = width;
        nearHeight = height;
        kind = NEAR_SIZE;
    }

    final void copy(FigureLayout l) {
        trans = l.trans;
        all = l.all;
        scaleX = l.scaleX;
        scaleY = l.scaleY;
        centerX = l.centerX;
        centerY = l.centerY;
        width = l.width;
        height = l.height;
        kind = l.kind;
        near = l.near;
        far = l.far;
        angle = l.angle;
        nearWidth = l.nearWidth;
        nearHeight = l.nearHeight;
    }

    // How many dots across and down 1 is (at a distance of 1, when it gets smaller with distance), and how near and far it's seen;
    // for a picture so big. Without a distance near is 0.
    final void view(float[] to, int w, int h) {
        to[2] = 0;
        to[3] = 0;
        if (kind == SCALE) {
            to[0] = scaleX / 4096f;
            to[1] = scaleY / 4096f;
        } else if (kind == SIZE) {
            to[0] = width == 0 ? 0 : (float) w / width;
            to[1] = height == 0 ? 0 : (float) h / height;
        } else {
            to[2] = near;
            to[3] = far;
            if (kind == ANGLE) {
                to[0] = to[1] = (float) (w / 2.0 * Math.cos(angle * (Math.PI / 4096)) / Math.sin(angle * (Math.PI / 4096)));
            } else {
                to[0] = nearWidth == 0 ? 0 : (float) w * near * 4096 / nearWidth;
                to[1] = nearHeight == 0 ? 0 : (float) h * near * 4096 / nearHeight;
            }
        }
    }
}
