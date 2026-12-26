/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public class Texture2D extends Transformable {
    public static final int FILTER_BASE_LEVEL = 208;
    public static final int FILTER_LINEAR = 209;
    public static final int FILTER_NEAREST = 210;
    public static final int FUNC_ADD = 224;
    public static final int FUNC_BLEND = 225;
    public static final int FUNC_DECAL = 226;
    public static final int FUNC_MODULATE = 227;
    public static final int FUNC_REPLACE = 228;
    public static final int WRAP_CLAMP = 240;
    public static final int WRAP_REPEAT = 241;

    static final int BIGGEST = 1024;

    Image2D image;
    int wrapS = WRAP_REPEAT;
    int wrapT = WRAP_REPEAT;
    int level = FILTER_BASE_LEVEL;
    int filter = FILTER_NEAREST;
    int blending = FUNC_MODULATE;
    int color;

    public Texture2D(Image2D image) {
        setImage(image);
    }

    Object3D fresh() {
        Texture2D t = new Texture2D(image);
        t.wrapS = wrapS;
        t.wrapT = wrapT;
        t.level = level;
        t.filter = filter;
        t.blending = blending;
        t.color = color;
        return t;
    }

    int references(Object3D[] to, int at) {
        return add(to, super.references(to, at), image);
    }

    boolean animates(int property) {
        return property == AnimationTrack.COLOR || super.animates(property);
    }

    void animated(int property, float[] v) {
        if (property == AnimationTrack.COLOR) {
            color = color(v, 0);
        } else {
            super.animated(property, v);
        }
    }

    private static boolean good(int size) {
        return size <= BIGGEST && (size & size - 1) == 0;
    }

    public void setImage(Image2D image) {
        check(good(image.width) && good(image.height));
        this.image = image;
    }

    public Image2D getImage() {
        return image;
    }

    public void setFiltering(int level, int filter) {
        check(level >= FILTER_BASE_LEVEL && level <= FILTER_NEAREST && (filter == FILTER_LINEAR || filter == FILTER_NEAREST));
        this.level = level;
        this.filter = filter;
    }

    public int getLevelFilter() {
        return level;
    }

    public int getImageFilter() {
        return filter;
    }

    public void setWrapping(int s, int t) {
        check((s == WRAP_CLAMP || s == WRAP_REPEAT) && (t == WRAP_CLAMP || t == WRAP_REPEAT));
        wrapS = s;
        wrapT = t;
    }

    public int getWrappingS() {
        return wrapS;
    }

    public int getWrappingT() {
        return wrapT;
    }

    public void setBlending(int mode) {
        check(mode >= FUNC_ADD && mode <= FUNC_REPLACE);
        blending = mode;
    }

    public int getBlending() {
        return blending;
    }

    public void setBlendColor(int rgb) {
        color = rgb & 0xFFFFFF;
    }

    public int getBlendColor() {
        return color;
    }
}
