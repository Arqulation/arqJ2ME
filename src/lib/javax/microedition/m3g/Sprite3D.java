/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class Sprite3D extends Node {
    static final int MOST_CROP = 1024;

    final boolean scaled;
    Image2D image;
    Appearance appearance;
    int cropX;
    int cropY;
    int cropWidth;
    int cropHeight;

    public Sprite3D(boolean scaled, Image2D image, Appearance appearance) {
        this.scaled = scaled;
        this.appearance = appearance;
        setImage(image);
    }

    Object3D fresh() {
        Sprite3D s = new Sprite3D(scaled, image, appearance);
        s.setCrop(cropX, cropY, cropWidth, cropHeight);
        return s;
    }

    int references(Object3D[] to, int at) {
        return add(to, add(to, super.references(to, at), appearance), image);
    }

    boolean animates(int property) {
        return property == AnimationTrack.CROP || super.animates(property);
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.CROP) {
            cropX = round(v[0]);
            cropY = round(v[1]);
            if (v.length > 2) {
                cropWidth = round(clamp(v[2], -MOST_CROP, MOST_CROP));
                cropHeight = round(clamp(v[3], -MOST_CROP, MOST_CROP));
            }
        } else {
            super.animated(property, v);
        }
    }

    private static float apart(float[] v, int a, int b) {
        float x = v[a] / v[a + 3] - v[b] / v[b + 3];
        float y = v[a + 1] / v[a + 3] - v[b + 1] / v[b + 3];
        float z = v[a + 2] / v[a + 3] - v[b + 2] / v[b + 3];
        return (float) Math.sqrt(x * x + y * y + z * z);
    }

    // Where its middle is on a screen from -1 to 1, its size there when it's scaled, its depth and how far away it is. false when it's behind.
    boolean place(float[] view, float[] projection, float[] to) {
        float[] v = { 0, 0, 0, 1, 1, 0, 0, 1, 0, 1, 0, 1 };
        Render.transform(view, v);
        float x = v[0] / v[3];
        float y = v[1] / v[3];
        float z = v[2] / v[3];
        float[] p = { x, y, z, 1, x + apart(v, 4, 0), y, z, 1, x, y + apart(v, 8, 0), z, 1 };
        Render.transform(projection, p);
        if (!(p[3] > 0)) {
            return false;
        }
        to[0] = p[0] / p[3];
        to[1] = p[1] / p[3];
        to[2] = apart(p, 4, 0);
        to[3] = apart(p, 8, 0);
        to[4] = p[2] / p[3];
        to[5] = -z;
        return true;
    }

    // Whether there's something of it to see at a share of its width and height
    boolean solid(float across, float down) {
        int x = cropX + (int) ((cropWidth < 0 ? 1 - across : across) * Math.abs(cropWidth));
        int y = cropY + (int) ((cropHeight < 0 ? 1 - down : down) * Math.abs(cropHeight));
        if (x < 0 || y < 0 || x >= image.width || y >= image.height) {
            return false;
        }
        CompositingMode c = appearance.compositingMode;
        return image.alphaAt(x, y) >= (c == null ? 0 : c.threshold) * 255;
    }

    public boolean isScaled() {
        return scaled;
    }

    public void setAppearance(Appearance appearance) {
        this.appearance = appearance;
    }

    public Appearance getAppearance() {
        return appearance;
    }

    public void setImage(Image2D image) {
        cropWidth = Math.min(image.width, MOST_CROP);
        cropHeight = Math.min(image.height, MOST_CROP);
        cropX = 0;
        cropY = 0;
        this.image = image;
    }

    public Image2D getImage() {
        return image;
    }

    public void setCrop(int x, int y, int width, int height) {
        check(Math.abs(width) <= MOST_CROP && Math.abs(height) <= MOST_CROP);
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
