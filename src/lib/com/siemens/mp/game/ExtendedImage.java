/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import com.siemens.mp.misc.NativeMem;
import javax.microedition.lcdui.Image;

public class ExtendedImage extends NativeMem {
    private final Image image;
    private final int[] dots;
    private final int width;
    private final int height;

    public ExtendedImage(Image image) {
        if ((image.getWidth() & 7) != 0) {
            throw new IllegalArgumentException();
        }
        this.image = image;
        dots = Image.pixelsOf(image);
        width = image.getWidth();
        height = image.getHeight();
    }

    public Image getImage() {
        return image;
    }

    public void setPixel(int x, int y, byte color) {
        if (x >= 0 && y >= 0 && x < width && y < height) {
            dots[y * width + x] = color == 0 ? -1 : 0xff000000;
        }
    }

    public int getPixel(int x, int y) {
        return x >= 0 && y >= 0 && x < width && y < height && (dots[y * width + x] & 0x80) == 0 ? 1 : 0;
    }

    public void setPixels(byte[] pixels, int x, int y, int w, int h) {
        for (int i = 0; i < w * h && i >> 3 < pixels.length; i++) {   // (games give less than they say)
            setPixel(x + i % w, y + i / w, (byte) (pixels[i >> 3] >> 7 - (i & 7) & 1));
        }
    }

    public void getPixelBytes(byte[] pixels, int x, int y, int w, int h) {
        for (int i = 0; i < w * h; i++) {
            int bit = 0x80 >> (i & 7);
            pixels[i >> 3] = (byte) (getPixel(x + i % w, y + i / w) != 0 ? pixels[i >> 3] | bit : pixels[i >> 3] & ~bit);
        }
    }

    public void clear(byte color) {
        for (int i = 0; i < dots.length; i++) {
            dots[i] = color == 0 ? -1 : 0xff000000;
        }
    }

    public void blitToScreen(int x, int y) {
        arq.Phone.flush(dots, width, height, 0, 0, width, height, x, y);
    }
}
