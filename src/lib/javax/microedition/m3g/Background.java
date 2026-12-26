/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Background extends Object3D {
    public static final int BORDER = 32;
    public static final int REPEAT = 33;

    boolean colorClear = true;
    boolean depthClear = true;
    int color;
    Image2D image;
    int modeX = BORDER;
    int modeY = BORDER;
    int cropX;
    int cropY;
    int cropWidth;
    int cropHeight;

    public Background() {
    }

    Object3D fresh() {
        Background b = new Background();
        b.colorClear = colorClear;
        b.depthClear = depthClear;
        b.color = color;
        b.image = image;
        b.modeX = modeX;
        b.modeY = modeY;
        b.cropX = cropX;
        b.cropY = cropY;
        b.cropWidth = cropWidth;
        b.cropHeight = cropHeight;
        return b;
    }

    int references(Object3D[] to, int at) {
        return add(to, super.references(to, at), image);
    }

    boolean animates(int property) {
        return property == AnimationTrack.ALPHA || property == AnimationTrack.COLOR || property == AnimationTrack.CROP;
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.ALPHA) {
            color = alpha(v[0], color);
        } else if (property == AnimationTrack.COLOR) {
            color = color(v, color);
        } else {
            cropX = round(v[0]);
            cropY = round(v[1]);
            if (v.length > 2) {
                cropWidth = Math.max(round(v[2]), 0);
                cropHeight = Math.max(round(v[3]), 0);
            }
        }
    }

    public void setColorClearEnable(boolean on) {
        colorClear = on;
    }

    public boolean isColorClearEnabled() {
        return colorClear;
    }

    public void setDepthClearEnable(boolean on) {
        depthClear = on;
    }

    public boolean isDepthClearEnabled() {
        return depthClear;
    }

    public void setColor(int argb) {
        color = argb;
    }

    public int getColor() {
        return color;
    }

    public void setImage(Image2D image) {
        check(image == null || image.format == Image2D.RGB || image.format == Image2D.RGBA);
        this.image = image;
        if (image != null) {
            setCrop(0, 0, image.width, image.height);
        }
    }

    public Image2D getImage() {
        return image;
    }

    public void setImageMode(int x, int y) {
        check((x == BORDER || x == REPEAT) && (y == BORDER || y == REPEAT));
        modeX = x;
        modeY = y;
    }

    public int getImageModeX() {
        return modeX;
    }

    public int getImageModeY() {
        return modeY;
    }

    public void setCrop(int x, int y, int width, int height) {
        check(width >= 0 && height >= 0);
        cropX = x;
        cropY = y;
        cropWidth = width;
        cropHeight = height;
    }

    public int getCropX() {
        return cropX;
    }

    public int getCropY() {
        return cropY;
    }

    public int getCropWidth() {
        return cropWidth;
    }

    public int getCropHeight() {
        return cropHeight;
    }
}
