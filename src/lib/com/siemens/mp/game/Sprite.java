/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class Sprite extends GraphicObject {
    private final Image picture;
    private final int width;
    private final int height;
    private final int frames;
    private int frame;
    private int x;
    private int y;
    private int hitX;
    private int hitY;
    private int hitW;
    private int hitH;

    public Sprite(Image pixels, Image mask, int numFrames) {
        this(picture(pixels, mask), numFrames);
    }

    public Sprite(ExtendedImage pixels, ExtendedImage mask, int numFrames) {
        this(picture(pixels.getImage(), mask == null ? null : mask.getImage()), numFrames);
    }

    public Sprite(byte[] pixels, int offset, int width, int height, byte[] mask, int maskOffset, int numFrames) {
        this(picture(pixels, mask, width, height * numFrames), numFrames);
    }

    private Sprite(Image picture, int numFrames) {
        if ((picture.getWidth() & 7) != 0 || numFrames <= 0 || picture.getHeight() % numFrames != 0) {
            throw new IllegalArgumentException();
        }
        this.picture = picture;
        frames = numFrames;
        width = hitW = picture.getWidth();
        height = hitH = picture.getHeight() / numFrames;
    }

    void paint(Graphics g, int left, int top) {
        g.drawRegion(picture, 0, frame * height, width, height, 0, left + x, top + y, 0);
    }

    public void setPosition(int x, int y) {
        this.x = x;
        this.y = y;
    }

    public int getXPosition() {
        return x;
    }

    public int getYPosition() {
        return y;
    }

    public void setCollisionRectangle(int x, int y, int width, int height) {
        hitX = x;
        hitY = y;
        hitW = width;
        hitH = height;
    }

    public void setFrame(int number) {
        if (number < 0 || number >= frames) {
            throw new IllegalArgumentException();
        }
        frame = number;
    }

    public int getFrame() {
        return frame;
    }

    public boolean isCollidingWith(Sprite other) {
        return x + hitX < other.x + other.hitX + other.hitW && other.x + other.hitX < x + hitX + hitW
                && y + hitY < other.y + other.hitY + other.hitH && other.y + other.hitY < y + hitY + hitH;
    }

    public boolean isCollidingWithPos(int atX, int atY) {
        return atX >= x + hitX && atX < x + hitX + hitW && atY >= y + hitY && atY < y + hitY + hitH;
    }
}
