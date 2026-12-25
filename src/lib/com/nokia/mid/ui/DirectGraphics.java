/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.ui;

import javax.microedition.lcdui.Image;

public interface DirectGraphics {
    int FLIP_HORIZONTAL = 0x2000;
    int FLIP_VERTICAL = 0x4000;
    int ROTATE_90 = 90;
    int ROTATE_180 = 180;
    int ROTATE_270 = 270;
    int TYPE_BYTE_1_GRAY_VERTICAL = -1;
    int TYPE_BYTE_1_GRAY = 1;
    int TYPE_BYTE_2_GRAY = 2;
    int TYPE_BYTE_4_GRAY = 4;
    int TYPE_BYTE_8_GRAY = 8;
    int TYPE_BYTE_332_RGB = 332;
    int TYPE_USHORT_444_RGB = 444;
    int TYPE_USHORT_4444_ARGB = 4444;
    int TYPE_USHORT_555_RGB = 555;
    int TYPE_USHORT_1555_ARGB = 1555;
    int TYPE_USHORT_565_RGB = 565;
    int TYPE_INT_888_RGB = 888;
    int TYPE_INT_8888_ARGB = 8888;

    void setARGBColor(int argb);

    void drawImage(Image image, int x, int y, int anchor, int manipulation);

    void drawTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb);

    void fillTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb);

    void drawPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb);

    void fillPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb);

    void drawPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int manipulation, int format);

    void drawPixels(short[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format);

    void drawPixels(int[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format);

    void getPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int format);

    void getPixels(short[] pixels, int offset, int scan, int x, int y, int w, int h, int format);

    void getPixels(int[] pixels, int offset, int scan, int x, int y, int w, int h, int format);

    int getNativePixelFormat();

    int getAlphaComponent();
}
