/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.ui;

import java.io.ByteArrayInputStream;
import java.io.IOException;

public class Image {
    public static final int COLOR_BMP_8BIT = 5;

    private javax.microedition.lcdui.Image own;

    protected Image() {
    }

    public Image(int width, int height) {
        own = javax.microedition.lcdui.Image.createImage(width, height);
    }

    public Image(Image image) {
        own = javax.microedition.lcdui.Image.createImage(image.own.getWidth(), image.own.getHeight());
        own.getGraphics().drawImage(image.own, 0, 0, 0);
    }

    public Image(byte[] bytes, int width, int height) {
        own = createImageFromBitmap(bytes, width, height);
    }

    public Image(byte[] bytes, int width, int height, boolean transparent) {
        own = transparent ? createTransparentImageFromBitmap(bytes, width, height) : createImageFromBitmap(bytes, width, height);
    }

    public Image(String name, boolean scale) throws IOException {
        own = scale ? createImageWithScaling(name) : createImageWithoutScaling(name);
    }

    public Image(byte[] data) {
        own = javax.microedition.lcdui.Image.createImage(data, 0, data.length);
    }

    public Image(byte[] bytes, int width, int height, int type) throws IOException {
        own = createRGBImage(bytes, width, height, type);
    }

    public int getHeight() {
        return own.getHeight();
    }

    public int getWidth() {
        return own.getWidth();
    }

    protected static javax.microedition.lcdui.Image scaled(javax.microedition.lcdui.Image image, int w, int h) {
        int oldW = image.getWidth();
        int oldH = image.getHeight();
        if (w == oldW && h == oldH) {
            return image;
        }
        int[] from = javax.microedition.lcdui.Image.pixelsOf(image);
        int[] to = new int[w * h];
        for (int y = 0; y < h; y++) {
            int row = y * oldH / h * oldW;
            for (int x = 0; x < w; x++) {
                to[y * w + x] = from[row + x * oldW / w];
            }
        }
        return javax.microedition.lcdui.Image.createRGBImage(to, w, h, true);
    }

    public static javax.microedition.lcdui.Image createImageWithScaling(String name) throws IOException {
        javax.microedition.lcdui.Image image = javax.microedition.lcdui.Image.createImage(name);
        int w = arq.Phone.width();
        int h = arq.Phone.height();
        if (image.getWidth() <= w && image.getHeight() <= h) {
            return image;
        }
        boolean wide = image.getWidth() * h > image.getHeight() * w;
        int high = wide ? image.getHeight() * w / image.getWidth() : h;
        int across = wide ? w : image.getWidth() * h / image.getHeight();
        return scaled(image, across < 1 ? 1 : across, high < 1 ? 1 : high);
    }

    public static javax.microedition.lcdui.Image createImageWithoutScaling(String name) throws IOException {
        return javax.microedition.lcdui.Image.createImage(name);
    }

    // One bit a dot, black where it's set
    public static javax.microedition.lcdui.Image createImageFromBitmap(byte[] data, int width, int height) {
        int[] dots = new int[width * height];
        int scan = width + 7 >> 3;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                dots[y * width + x] = (data[y * scan + (x >> 3)] >> 7 - (x & 7) & 1) != 0 ? 0xff000000 : -1;
            }
        }
        return javax.microedition.lcdui.Image.createRGBImage(dots, width, height, false);
    }

    private static final int[] TWO_BITS = { 0, -1, 0xff000000, 0xff000000 };

    public static javax.microedition.lcdui.Image createTransparentImageFromBitmap(byte[] data, int width, int height) {
        int[] dots = new int[width * height];
        int scan = width + 3 >> 2;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                dots[y * width + x] = TWO_BITS[data[y * scan + (x >> 2)] >> 6 - (x & 3) * 2 & 3];
            }
        }
        return javax.microedition.lcdui.Image.createRGBImage(dots, width, height, true);
    }

    // A byte a dot: 3 bits of red, 3 of green and 2 of blue, 0xC0 for none
    public static javax.microedition.lcdui.Image createRGBImage(byte[] data, int width, int height, int type) throws IOException {
        if (type != COLOR_BMP_8BIT) {
            throw new IOException();
        }
        if (width <= 0 || height <= 0) {
            throw new ArrayIndexOutOfBoundsException();
        }
        int[] dots = new int[width * height];
        for (int i = 0; i < dots.length; i++) {
            int c = i < data.length ? data[i] & 255 : 0xc0;   // (a game with two dots in a byte lacks the last of 3x3)
            if (c != 0xc0) {
                dots[i] = 0xff000000 | (c >> 5) * 255 / 7 << 16 | (c >> 2 & 7) * 255 / 7 << 8 | (c & 3) * 85;
            }
        }
        return javax.microedition.lcdui.Image.createRGBImage(dots, width, height, true);
    }

    private static void swap(int[] dots, int a, int b) {
        int dot = dots[a];
        dots[a] = dots[b];
        dots[b] = dot;
    }

    // At its horizontal axis: the top goes to the bottom
    public static void mirrorImageHorizontally(javax.microedition.lcdui.Image image) {
        int[] dots = javax.microedition.lcdui.Image.pixelsOf(image);
        int w = image.getWidth();
        int h = image.getHeight();
        for (int y = 0; y < h / 2; y++) {
            for (int x = 0; x < w; x++) {
                swap(dots, y * w + x, (h - 1 - y) * w + x);
            }
        }
    }

    public static void mirrorImageVertically(javax.microedition.lcdui.Image image) {
        int[] dots = javax.microedition.lcdui.Image.pixelsOf(image);
        int w = image.getWidth();
        int h = image.getHeight();
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w / 2; x++) {
                swap(dots, y * w + x, y * w + w - 1 - x);
            }
        }
    }

    public static Image getNativeImage(javax.microedition.lcdui.Image image) {
        Image one = new Image();
        one.own = image;
        return one;
    }
}
