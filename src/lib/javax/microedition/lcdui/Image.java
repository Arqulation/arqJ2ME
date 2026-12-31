/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Resource;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;

public class Image {
    final int[] pixels;
    final int width;
    final int height;
    final boolean alpha;      // some of it may be see-through
    private final boolean mutable;

    Image(int[] pixels, int width, int height, boolean alpha, boolean mutable) {
        this.pixels = pixels;
        this.width = width;
        this.height = height;
        this.alpha = alpha;
        this.mutable = mutable;
    }

    // Not MIDP's: for the makers' classes, a picture to draw on that starts as one color
    public static Image make(int width, int height, int argb) {
        if (width <= 0 || height <= 0) {
            throw new IllegalArgumentException();
        }
        int[] pixels = new int[width * height];
        Image image = new Image(pixels, width, height, argb >>> 24 != 255, true);
        Graphics g = new Graphics(pixels, width, height);
        Graphics.setAlphaColor(g, argb);
        g.fillRect(0, 0, width, height);
        return image;
    }

    // And one to draw on from a file's bytes
    public static Image makeFrom(byte[] data, int from, int count) {
        Image read = createImage(data, from, count);
        return new Image(read.pixels, read.width, read.height, read.alpha, true);
    }

    public static int[] pixelsOf(Image image) {
        return image.pixels;
    }

    // (Siemens' phones had theirs in this class too)
    public static Image createImageFromBitmap(byte[] data, int width, int height) {
        return com.siemens.mp.ui.Image.createImageFromBitmap(data, width, height);
    }

    public static Image createImage(int width, int height) {
        return make(width, height, -1);
    }

    public static Image createImage(Image source) {
        return source.mutable ? createImage(source, 0, 0, source.width, source.height, 0) : source;
    }

    public static Image createImage(Image source, int x, int y, int w, int h, int turn) {
        if (turn < 0 || turn > 7 || w <= 0 || h <= 0 || x < 0 || y < 0 || x > source.width - w || y > source.height - h) {
            throw new IllegalArgumentException();
        }
        int wide = (turn & 4) != 0 ? h : w;
        int high = (turn & 4) != 0 ? w : h;
        int[] pixels = new int[wide * high];
        new Graphics(pixels, wide, high).drawRegion(source, x, y, w, h, turn, 0, 0, 0);
        return new Image(pixels, wide, high, source.alpha, false);
    }

    private static native int[] decode(byte[] data, int from, int count, int[] about);

    private static Image read(byte[] data, int from, int count) {
        int[] about = new int[3];
        int[] pixels = decode(data, from, count, about);
        return pixels == null ? null : new Image(pixels, about[0], about[1], about[2] != 0, false);
    }

    public static Image createImage(byte[] data, int from, int count) {
        if (from < 0 || count < 0 || from > data.length - count) {
            throw new ArrayIndexOutOfBoundsException();
        }
        Image image = read(data, from, count);
        if (image == null) {
            throw new IllegalArgumentException();
        }
        return image;
    }

    public static Image createImage(InputStream in) throws IOException {
        ByteArrayOutputStream all = new ByteArrayOutputStream(in.available() + 32);
        byte[] some = new byte[1024];
        for (int n = in.read(some); n > 0; n = in.read(some)) {
            all.write(some, 0, n);
        }
        byte[] data = all.toByteArray();
        Image image = read(data, 0, data.length);
        if (image == null) {
            throw new IOException();
        }
        return image;
    }

    public static Image createImage(String name) throws IOException {
        InputStream in = Resource.open(name.startsWith("/") ? name.substring(1) : name);
        if (in == null) {
            throw new IOException(name);
        }
        byte[] data = new byte[in.available()];
        in.read(data, 0, data.length);
        Image image = read(data, 0, data.length);
        if (image == null) {
            throw new IOException(name);
        }
        return image;
    }

    public static Image createRGBImage(int[] rgb, int width, int height, boolean alpha) {
        if (width <= 0 || height <= 0) {
            throw new IllegalArgumentException();
        }
        int[] pixels = new int[width * height];
        if (rgb.length < pixels.length) {
            throw new ArrayIndexOutOfBoundsException();
        }
        if (alpha) {
            System.arraycopy(rgb, 0, pixels, 0, pixels.length);
        } else {
            new Graphics(pixels, width, height).drawRGB(rgb, 0, width, 0, 0, width, height, false);
        }
        return new Image(pixels, width, height, alpha, false);
    }

    public Graphics getGraphics() {
        if (!mutable) {
            throw new IllegalStateException();
        }
        return new Graphics(pixels, width, height);
    }

    public int getWidth() {
        return width;
    }

    public int getHeight() {
        return height;
    }

    public boolean isMutable() {
        return mutable;
    }

    public void getRGB(int[] into, int offset, int scan, int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) {
            return;
        }
        if (x < 0 || y < 0 || x > width - w || y > height - h || (scan < 0 ? -scan : scan) < w) {
            throw new IllegalArgumentException();
        }
        for (int row = 0; row < h; row++) {
            System.arraycopy(pixels, (y + row) * width + x, into, offset + row * scan, w);
        }
    }
}
