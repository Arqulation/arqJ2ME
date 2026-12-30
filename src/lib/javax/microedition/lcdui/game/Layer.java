/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui.game;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public abstract class Layer {
    int x;
    int y;
    int width;
    int height;
    boolean visible = true;
    private Image layerImage;

    Layer(int width, int height) {
        if (width < 0 || height < 0) {
            throw new IllegalArgumentException();
        }
        this.width = width;
        this.height = height;
    }

    // (This and the next two are only in Siemens' older package, which is this one under another name)
    protected Layer(Image image) {
        this(image.getWidth(), image.getHeight());
        layerImage = image;
    }

    protected Image getLayerImage() {
        return layerImage;
    }

    protected void setLayerImage(Image image) {
        if (image == null) {
            throw new NullPointerException();
        }
        layerImage = image;
    }

    public void setPosition(int x, int y) {
        this.x = x;
        this.y = y;
    }

    public void move(int dx, int dy) {
        x += dx;
        y += dy;
    }

    public final int getX() {
        return x;
    }

    public final int getY() {
        return y;
    }

    public final int getWidth() {
        return width;
    }

    public final int getHeight() {
        return height;
    }

    public void setVisible(boolean visible) {
        this.visible = visible;
    }

    public final boolean isVisible() {
        return visible;
    }

    public abstract void paint(Graphics g);
}
