/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

import java.io.ByteArrayInputStream;
import java.io.IOException;

public class Image extends com.siemens.mp.ui.Image {
    private Image() {
    }

    public static void writeBmpToFile(javax.microedition.lcdui.Image image, String filename) throws IOException {
        throw new IOException();
    }

    public static void writeImageToFile(javax.microedition.lcdui.Image image, String filename, int kind) throws IOException {
        throw new IOException();
    }

    public static javax.microedition.lcdui.Image createImageFromFile(String filename, boolean fit) throws IOException {
        return createImageFromFile(filename, fit ? arq.Phone.width() : 0, fit ? arq.Phone.height() : 0);
    }

    public static javax.microedition.lcdui.Image createImageFromFile(String filename, int w, int h) throws IOException {
        com.siemens.mp.io.File files = new com.siemens.mp.io.File();
        if (com.siemens.mp.io.File.exists(filename) != 1) {
            throw new IOException(filename);
        }
        int file = files.open(filename);
        byte[] data = new byte[files.length(file)];
        files.read(file, data, 0, data.length);
        files.close(file);
        javax.microedition.lcdui.Image image = javax.microedition.lcdui.Image.createImage(new ByteArrayInputStream(data));
        return scaled(image, w > 0 ? w : image.getWidth(), h > 0 ? h : image.getHeight());
    }

    private static int placeOf(javax.microedition.lcdui.Image image, int x, int y) {
        if (x < 0 || y < 0 || x >= image.getWidth() || y >= image.getHeight()) {
            throw new IllegalArgumentException();
        }
        return y * image.getWidth() + x;
    }

    public static int getPixelColor(javax.microedition.lcdui.Image image, int x, int y) {
        return javax.microedition.lcdui.Image.pixelsOf(image)[placeOf(image, x, y)];
    }

    public static void setPixelColor(javax.microedition.lcdui.Image image, int x, int y, int color) {
        javax.microedition.lcdui.Image.pixelsOf(image)[placeOf(image, x, y)] = color;
    }
}
