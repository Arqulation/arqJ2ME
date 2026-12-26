/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;
import javax.microedition.lcdui.Image;

public class Image2D extends Object3D {
    public static final int ALPHA = 96;
    public static final int LUMINANCE = 97;
    public static final int LUMINANCE_ALPHA = 98;
    public static final int RGB = 99;
    public static final int RGBA = 100;

    private static final byte[] BYTES = { 1, 1, 2, 3, 4 };

    final int format;
    final int width;
    final int height;
    final byte[] pixels;    // in the format, or the palette's numbers
    int[] palette;          // 0xAARRGGBB, null for none
    private final boolean mutable;

    static int bytes(int format) {
        check(format >= ALPHA && format <= RGBA);
        return BYTES[format - ALPHA];
    }

    Image2D(int format, int width, int height, boolean mutable, int each) {
        bytes(format);
        check(width > 0 && height > 0 && width <= (1 << 26) / height);
        this.format = format;
        this.width = width;
        this.height = height;
        this.mutable = mutable;
        pixels = new byte[width * height * each];
    }

    public Image2D(int format, Object image) {
        this(format, size(image).getWidth(), size(image).getHeight(), false, bytes(format));
        Image from = (Image) image;
        int[] all = Image.pixelsOf(from);
        Render.pack(pixels, all, format);
    }

    private static Image size(Object image) {
        if (image == null) {
            throw new NullPointerException();
        }
        check(image instanceof Image);
        return (Image) image;
    }

    public Image2D(int format, int width, int height, byte[] image) {
        this(format, width, height, false, bytes(format));
        check(image.length >= pixels.length);
        System.arraycopy(image, 0, pixels, 0, pixels.length);
    }

    public Image2D(int format, int width, int height, byte[] image, byte[] colors) {
        this(format, width, height, false, 1);
        int each = bytes(format);
        check(image.length >= pixels.length && (colors.length >= 256 * each || colors.length % each == 0));
        System.arraycopy(image, 0, pixels, 0, pixels.length);
        byte[] all = new byte[256 * each];
        System.arraycopy(colors, 0, all, 0, Math.min(colors.length, all.length));
        palette = new int[256];
        Render.unpack(palette, all, format);
    }

    public Image2D(int format, int width, int height) {
        this(format, width, height, true, bytes(format));
        for (int i = 0; i < pixels.length; i++) {
            pixels[i] = -1;
        }
    }

    Object3D fresh() {
        Image2D i = new Image2D(format, width, height, mutable, palette == null ? bytes(format) : 1);
        System.arraycopy(pixels, 0, i.pixels, 0, pixels.length);
        i.palette = palette;
        return i;
    }

    int alphaAt(int x, int y) {
        int at = y * width + x;
        if (palette != null) {
            return palette[pixels[at] & 255] >>> 24;
        }
        return format == ALPHA ? pixels[at] & 255 : format == LUMINANCE_ALPHA ? pixels[at * 2 + 1] & 255 : format == RGBA ? pixels[at * 4 + 3] & 255 : 255;
    }

    public void set(int x, int y, int w, int h, byte[] image) {
        if (image == null) {
            throw new NullPointerException();
        }
        if (!mutable) {
            throw new IllegalStateException();
        }
        int each = bytes(format);
        check(x >= 0 && y >= 0 && w > 0 && h > 0 && w <= width - x && h <= height - y && image.length >= w * h * each);
        for (int row = 0; row < h; row++) {
            System.arraycopy(image, row * w * each, pixels, ((y + row) * width + x) * each, w * each);
        }
    }

    public boolean isMutable() {
        return mutable;
    }

    public int getFormat() {
        return format;
    }

    public int getWidth() {
        return width;
    }

    public int getHeight() {
        return height;
    }
}
