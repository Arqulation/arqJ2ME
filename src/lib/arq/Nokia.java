/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import com.nokia.mid.ui.DirectGraphics;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

// com.nokia.mid.ui.DirectGraphics, over a Graphics
public final class Nokia implements DirectGraphics {
    private final Graphics g;

    public Nokia(Graphics g) {
        if (g == null) {
            throw new NullPointerException();
        }
        this.g = g;
    }

    // Sprite's TRANS_ number for turning left by quarters and then flipping
    private static final byte[] TURNS = { 0, 6, 3, 5 };
    private static final byte[] TURNS_ACROSS = { 2, 7, 1, 4 };
    private static final byte[] TURNS_DOWN = { 1, 4, 2, 7 };

    private static int turn(int manipulation) {
        int angle = manipulation & 0x1fff;
        boolean across = (manipulation & FLIP_HORIZONTAL) != 0;
        boolean down = (manipulation & FLIP_VERTICAL) != 0;
        if (angle % 90 != 0 || (manipulation & ~0x7fff) != 0) {
            throw new IllegalArgumentException();
        }
        int quarters = angle / 90 & 3;
        if (across && down) {
            return TURNS[quarters + 2 & 3];
        }
        return across ? TURNS_ACROSS[quarters] : down ? TURNS_DOWN[quarters] : TURNS[quarters];
    }

    public void setARGBColor(int argb) {
        Graphics.setAlphaColor(g, argb);
    }

    public int getAlphaComponent() {
        return Graphics.getAlphaColor(g) >>> 24;
    }

    public int getNativePixelFormat() {
        return TYPE_USHORT_444_RGB;
    }

    public void drawImage(Image image, int x, int y, int anchor, int manipulation) {
        int turn = turn(manipulation);
        try {
            g.drawRegion(image, 0, 0, image.getWidth(), image.getHeight(), turn, x, y, anchor);
        } catch (IllegalArgumentException e) {
            if (!image.isMutable()) {
                throw e;
            }
            // (MIDP's can't draw an image on itself, but games have Nokia's do so)
            g.drawRegion(Image.createImage(image), 0, 0, image.getWidth(), image.getHeight(), turn, x, y, anchor);
        }
    }

    private static void check(boolean good) {
        if (!good) {
            throw new IllegalArgumentException();
        }
    }

    private static boolean ofBytes(int format) {
        return format == TYPE_BYTE_1_GRAY || format == TYPE_BYTE_1_GRAY_VERTICAL || format == TYPE_BYTE_2_GRAY || format == TYPE_BYTE_4_GRAY
                || format == TYPE_BYTE_8_GRAY || format == TYPE_BYTE_332_RGB;
    }

    private static boolean ofShorts(int format) {
        return format == TYPE_USHORT_444_RGB || format == TYPE_USHORT_4444_ARGB || format == TYPE_USHORT_555_RGB || format == TYPE_USHORT_1555_ARGB
                || format == TYPE_USHORT_565_RGB;
    }

    private static boolean ofInts(int format) {
        return format == TYPE_INT_888_RGB || format == TYPE_INT_8888_ARGB;
    }

    public void drawPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        check(ofBytes(format) && w >= 0 && h >= 0);
        draw(g, pixels, mask, false, offset, scan, x, y, w, h, turn(manipulation), format);
    }

    public void drawPixels(short[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        check(ofShorts(format) && w >= 0 && h >= 0);
        draw(g, pixels, null, transparency, offset, scan, x, y, w, h, turn(manipulation), format);
    }

    public void drawPixels(int[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        check(ofInts(format) && w >= 0 && h >= 0);
        draw(g, pixels, null, transparency, offset, scan, x, y, w, h, turn(manipulation), format);
    }

    public void getPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int format) {
        check(ofBytes(format) && w >= 0 && h >= 0);
        get(g, pixels, mask, offset, scan, x, y, w, h, format);
    }

    public void getPixels(short[] pixels, int offset, int scan, int x, int y, int w, int h, int format) {
        check(ofShorts(format) && w >= 0 && h >= 0);
        get(g, pixels, null, offset, scan, x, y, w, h, format);
    }

    public void getPixels(int[] pixels, int offset, int scan, int x, int y, int w, int h, int format) {
        check(ofInts(format) && w >= 0 && h >= 0);
        get(g, pixels, null, offset, scan, x, y, w, h, format);
    }

    public void drawPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb) {
        setARGBColor(argb);
        for (int i = 0; i < count; i++) {
            int k = i + 1 == count ? 0 : i + 1;
            g.drawLine(xs[fromX + i], ys[fromY + i], xs[fromX + k], ys[fromY + k]);
        }
    }

    public void fillPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb) {
        setARGBColor(argb);
        fill(g, xs, fromX, ys, fromY, count);
    }

    public void drawTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb) {
        setARGBColor(argb);
        g.drawLine(ax, ay, bx, by);
        g.drawLine(bx, by, cx, cy);
        g.drawLine(cx, cy, ax, ay);
    }

    public void fillTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb) {
        setARGBColor(argb);
        g.fillTriangle(ax, ay, bx, by, cx, cy);
    }

    private static native void draw(Graphics g, Object pixels, byte[] mask, boolean transparency, int offset, int scan, int x, int y, int w, int h,
            int turn, int format);

    private static native void get(Graphics g, Object pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int format);

    private static native void fill(Graphics g, int[] xs, int fromX, int[] ys, int fromY, int count);
}
