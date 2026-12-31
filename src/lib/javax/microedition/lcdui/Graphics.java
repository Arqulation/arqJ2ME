/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Nokia;
import com.nokia.mid.ui.DirectGraphics;

// (Some games cast it to Nokia's DirectGraphics, and don't ask DirectUtils for one)
public class Graphics implements DirectGraphics {
    public static final int HCENTER = 1;
    public static final int VCENTER = 2;
    public static final int LEFT = 4;
    public static final int RIGHT = 8;
    public static final int TOP = 16;
    public static final int BOTTOM = 32;
    public static final int BASELINE = 64;
    public static final int SOLID = 0;
    public static final int DOTTED = 1;

    // Read by src/phone/graphics.c, by these names
    private final int[] pixels;
    private final int width;
    private final int height;
    private int x0;          // the clip, in the picture's dots
    private int y0;
    private int x1;
    private int y1;
    private int tx;          // where 0, 0 is in the picture: the part's corner, and what's been translated
    private int ty;
    private int cornerX;     // the part's corner alone, which a game isn't told of: to it, what it paints starts at 0, 0
    private int cornerY;
    private int color = 0xff000000;
    private int dotted;

    private int leastX;      // the clip can't leave these: the part being painted
    private int leastY;
    private int mostX;
    private int mostY;
    private Font font = Font.getDefaultFont();

    Graphics(int[] pixels, int width, int height) {
        this.pixels = pixels;
        this.width = width;
        this.height = height;
        mostX = x1 = width;
        mostY = y1 = height;
    }

    // The clip as it is becomes as large as it can be
    void limit() {
        leastX = x0;
        leastY = y0;
        mostX = x1;
        mostY = y1;
    }

    // A new one for part of the picture, its corner at ox, oy
    Graphics part(int x, int y, int w, int h, int ox, int oy) {
        Graphics g = new Graphics(pixels, width, height);
        g.setClip(x, y, w, h);
        g.limit();
        g.tx = g.cornerX = ox;
        g.ty = g.cornerY = oy;
        return g;
    }

    // As it was when it was new
    void start(int x, int y, int w, int h) {
        tx = ty = dotted = 0;
        color = 0xff000000;
        font = Font.getDefaultFont();
        setClip(x, y, w, h);
    }

    public void translate(int x, int y) {
        tx += x;
        ty += y;
    }

    public int getTranslateX() {
        return tx - cornerX;
    }

    public int getTranslateY() {
        return ty - cornerY;
    }

    public int getColor() {
        return color & 0xffffff;
    }

    public int getRedComponent() {
        return color >> 16 & 255;
    }

    public int getGreenComponent() {
        return color >> 8 & 255;
    }

    public int getBlueComponent() {
        return color & 255;
    }

    public int getGrayScale() {
        return (getRedComponent() * 77 + getGreenComponent() * 151 + getBlueComponent() * 28) >> 8;
    }

    public void setColor(int red, int green, int blue) {
        // (MIDP refuses a part over 255, but games that fade a color past the end count on phones that didn't)
        color = 0xff000000 | (red & 255) << 16 | (green & 255) << 8 | blue & 255;
    }

    public void setColor(int rgb) {
        color = 0xff000000 | rgb;
    }

    // Not MIDP's: a color that's see-through, for the makers' classes
    public static void setAlphaColor(Graphics g, int argb) {
        g.color = argb;
    }

    public static int getAlphaColor(Graphics g) {
        return g.color;
    }

    // Not MIDP's either: the picture as it is, for reading it back
    // For Graphics3D: its picture's width and height, its clip and where its origin is
    public static void place(Graphics g, int[] to) {
        to[0] = g.width;
        to[1] = g.height;
        to[2] = Math.max(g.x0, 0);
        to[3] = Math.max(g.y0, 0);
        to[4] = Math.min(g.x1, g.width);
        to[5] = Math.min(g.y1, g.height);
        to[6] = g.tx;
        to[7] = g.ty;
    }

    public static int[] pixelsOf(Graphics g) {
        return g.pixels;
    }

    public static int widthOf(Graphics g) {
        return g.width;
    }

    public static int heightOf(Graphics g) {
        return g.height;
    }

    public void setGrayScale(int value) {
        setColor(value, value, value);
    }

    public int getDisplayColor(int rgb) {
        return rgb & 0xffffff;
    }

    public Font getFont() {
        return font;
    }

    public void setFont(Font font) {
        this.font = font == null ? Font.getDefaultFont() : font;
    }

    public void setStrokeStyle(int style) {
        if (style != SOLID && style != DOTTED) {
            throw new IllegalArgumentException();
        }
        dotted = style;
    }

    public int getStrokeStyle() {
        return dotted;
    }

    public int getClipX() {
        return x0 - tx;
    }

    public int getClipY() {
        return y0 - ty;
    }

    public int getClipWidth() {
        return x1 - x0;
    }

    public int getClipHeight() {
        return y1 - y0;
    }

    private void clip(int left, int top, int right, int bottom, int x, int y, int w, int h) {
        long fromX = (long) x + tx;
        long fromY = (long) y + ty;
        long toX = fromX + (w < 0 ? 0 : w);
        long toY = fromY + (h < 0 ? 0 : h);
        x0 = (int) (fromX < left ? left : fromX > right ? right : fromX);
        y0 = (int) (fromY < top ? top : fromY > bottom ? bottom : fromY);
        x1 = (int) (toX < x0 ? x0 : toX > right ? right : toX);
        y1 = (int) (toY < y0 ? y0 : toY > bottom ? bottom : toY);
    }

    public void setClip(int x, int y, int w, int h) {
        clip(leastX, leastY, mostX, mostY, x, y, w, h);
    }

    public void clipRect(int x, int y, int w, int h) {
        clip(x0, y0, x1, y1, x, y, w, h);
    }

    private native void fill(int x, int y, int w, int h);

    public void fillRect(int x, int y, int w, int h) {
        fill(x, y, w, h);
    }

    public native void drawLine(int fromX, int fromY, int toX, int toY);

    public native void drawRect(int x, int y, int w, int h);

    private native void roundRect(int x, int y, int w, int h, int arcWidth, int arcHeight, boolean fill);

    public void drawRoundRect(int x, int y, int w, int h, int arcWidth, int arcHeight) {
        roundRect(x, y, w, h, arcWidth, arcHeight, false);
    }

    public void fillRoundRect(int x, int y, int w, int h, int arcWidth, int arcHeight) {
        roundRect(x, y, w, h, arcWidth, arcHeight, true);
    }

    private native void arc(int x, int y, int w, int h, int start, int length, boolean fill);

    public void drawArc(int x, int y, int w, int h, int start, int length) {
        arc(x, y, w, h, start, length, false);
    }

    public void fillArc(int x, int y, int w, int h, int start, int length) {
        arc(x, y, w, h, start, length, true);
    }

    public native void fillTriangle(int ax, int ay, int bx, int by, int cx, int cy);

    private native void drawText(String text, int from, int count, int x, int y, int font);

    public void drawSubstring(String text, int from, int count, int x, int y, int anchor) {
        if (from < 0 || count < 0 || from > text.length() - count) {
            throw new StringIndexOutOfBoundsException();
        }
        if ((anchor & ~(HCENTER | VCENTER | LEFT | RIGHT | TOP | BOTTOM | BASELINE)) != 0) {
            throw new IllegalArgumentException();
        }
        if ((anchor & (HCENTER | RIGHT)) != 0) {
            int wide = font.substringWidth(text, from, count);
            x -= (anchor & RIGHT) != 0 ? wide : wide / 2;
        }
        if ((anchor & BOTTOM) != 0) {
            y -= font.getHeight();
        } else if ((anchor & BASELINE) != 0) {
            y -= font.getBaselinePosition();
        } else if ((anchor & VCENTER) != 0) {
            y -= font.getHeight() / 2;   // (MIDP has this for images only, but games ask for it)
        }
        drawText(text, from, count, x, y, font.number);
    }

    public void drawString(String text, int x, int y, int anchor) {
        drawSubstring(text, 0, text.length(), x, y, anchor);
    }

    public void drawChar(char c, int x, int y, int anchor) {
        drawSubstring(String.valueOf(c), 0, 1, x, y, anchor);
    }

    public void drawChars(char[] text, int from, int count, int x, int y, int anchor) {
        drawSubstring(new String(text, from, count), 0, count, x, y, anchor);
    }

    private native void drawPixels(int[] from, int width, int height, boolean alpha, int sx, int sy, int w, int h, int turn, int x, int y);

    // Where a w by h picture's corner is for an anchor
    private static int anchorX(int x, int w, int anchor) {
        if ((anchor & ~(HCENTER | VCENTER | LEFT | RIGHT | TOP | BOTTOM)) != 0) {
            throw new IllegalArgumentException();
        }
        return (anchor & RIGHT) != 0 ? x - w : (anchor & HCENTER) != 0 ? x - w / 2 : x;
    }

    private static int anchorY(int y, int h, int anchor) {
        return (anchor & BOTTOM) != 0 ? y - h : (anchor & VCENTER) != 0 ? y - h / 2 : y;
    }

    public void drawImage(Image image, int x, int y, int anchor) {
        int w = image.width;
        int h = image.height;
        drawPixels(image.pixels, w, h, image.alpha, 0, 0, w, h, 0, anchorX(x, w, anchor), anchorY(y, h, anchor));
    }

    public void drawRegion(Image image, int sx, int sy, int w, int h, int turn, int x, int y, int anchor) {
        if (turn < 0 || turn > 7 || w < 0 || h < 0 || image.pixels == pixels) {
            throw new IllegalArgumentException();
        }
        int wide = (turn & 4) != 0 ? h : w;
        int high = (turn & 4) != 0 ? w : h;
        x = anchorX(x, wide, anchor);
        y = anchorY(y, high, anchor);
        // (MIDP refuses a part that isn't all in the image, but games count on phones that drew what there is of it)
        if (sx <= -w || sy <= -h || sx >= image.width || sy >= image.height) {
            return;
        }
        int left = sx < 0 ? -sx : 0, top = sy < 0 ? -sy : 0;
        int right = sx > image.width - w ? sx - (image.width - w) : 0, bottom = sy > image.height - h ? sy - (image.height - h) : 0;
        int across = (turn & 2) != 0 ? right : left, down = (turn & 1) != 0 ? bottom : top;
        x += (turn & 4) != 0 ? down : across;
        y += (turn & 4) != 0 ? across : down;
        sx += left;
        sy += top;
        w -= left + right;
        h -= top + bottom;
        drawPixels(image.pixels, image.width, image.height, image.alpha, sx, sy, w, h, turn, x, y);
    }

    private native void drawRgb(int[] rgb, int offset, int scan, int x, int y, int w, int h, boolean alpha);

    public void drawRGB(int[] rgb, int offset, int scan, int x, int y, int w, int h, boolean alpha) {
        drawRgb(rgb, offset, scan, x, y, w, h, alpha);
    }

    private native void copy(int sx, int sy, int w, int h, int x, int y);

    public void copyArea(int sx, int sy, int w, int h, int x, int y, int anchor) {
        if (pixels == null) {
            throw new IllegalStateException();
        }
        copy(sx + tx, sy + ty, w, h, anchorX(x, w, anchor) + tx, anchorY(y, h, anchor) + ty);
    }

    // Nokia's part
    private Nokia nokia;

    private Nokia nokia() {
        if (nokia == null) {
            nokia = new Nokia(this);
        }
        return nokia;
    }

    public void setARGBColor(int argb) {
        color = argb;
    }

    public int getAlphaComponent() {
        return color >>> 24;
    }

    public int getNativePixelFormat() {
        return nokia().getNativePixelFormat();
    }

    public void drawImage(Image image, int x, int y, int anchor, int manipulation) {
        nokia().drawImage(image, x, y, anchor, manipulation);
    }

    public void drawTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb) {
        nokia().drawTriangle(ax, ay, bx, by, cx, cy, argb);
    }

    public void fillTriangle(int ax, int ay, int bx, int by, int cx, int cy, int argb) {
        nokia().fillTriangle(ax, ay, bx, by, cx, cy, argb);
    }

    public void drawPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb) {
        nokia().drawPolygon(xs, fromX, ys, fromY, count, argb);
    }

    public void fillPolygon(int[] xs, int fromX, int[] ys, int fromY, int count, int argb) {
        nokia().fillPolygon(xs, fromX, ys, fromY, count, argb);
    }

    public void drawPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        nokia().drawPixels(pixels, mask, offset, scan, x, y, w, h, manipulation, format);
    }

    public void drawPixels(short[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        nokia().drawPixels(pixels, transparency, offset, scan, x, y, w, h, manipulation, format);
    }

    public void drawPixels(int[] pixels, boolean transparency, int offset, int scan, int x, int y, int w, int h, int manipulation, int format) {
        nokia().drawPixels(pixels, transparency, offset, scan, x, y, w, h, manipulation, format);
    }

    public void getPixels(byte[] pixels, byte[] mask, int offset, int scan, int x, int y, int w, int h, int format) {
        nokia().getPixels(pixels, mask, offset, scan, x, y, w, h, format);
    }

    public void getPixels(short[] pixels, int offset, int scan, int x, int y, int w, int h, int format) {
        nokia().getPixels(pixels, offset, scan, x, y, w, h, format);
    }

    public void getPixels(int[] pixels, int offset, int scan, int x, int y, int w, int h, int format) {
        nokia().getPixels(pixels, offset, scan, x, y, w, h, format);
    }
}
