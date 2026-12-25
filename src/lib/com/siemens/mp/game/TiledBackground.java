/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.game;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class TiledBackground extends GraphicObject {
    private final Image tiles;
    private final byte[] map;
    private final int across;
    private final int down;
    private int x;
    private int y;

    public TiledBackground(Image pixels, Image mask, byte[] map, int across, int down) {
        this(picture(pixels, mask), map, across, down);
    }

    public TiledBackground(ExtendedImage pixels, ExtendedImage mask, byte[] map, int across, int down) {
        this(picture(pixels.getImage(), mask == null ? null : mask.getImage()), map, across, down);
    }

    public TiledBackground(byte[] pixels, byte[] mask, byte[] map, int across, int down) {
        this(picture(pixels, mask, 8, pixels.length), map, across, down);
    }

    private TiledBackground(Image tiles, byte[] map, int across, int down) {
        if (tiles.getWidth() != 8 || across <= 0 || down <= 0) {
            throw new IllegalArgumentException();
        }
        this.tiles = tiles;
        this.map = map;
        this.across = across;
        this.down = down;
    }

    public void setPositionInMap(int x, int y) {
        this.x = x;
        this.y = y;
    }

    // Tile 0 is see-through, 1 white, 2 black, and the picture's from 3 on
    void paint(Graphics g, int left, int top) {
        int right = left + g.getClipX() + g.getClipWidth();
        int bottom = top + g.getClipY() + g.getClipHeight();
        for (int row = 0; row < down; row++) {
            int atY = top + row * 8 - y;
            for (int i = 0; i < across && atY > -8 && atY < bottom; i++) {
                int tile = map[row * across + i] & 255;
                int atX = left + i * 8 - x;
                if (tile == 0 || atX <= -8 || atX >= right) {
                    continue;
                }
                if (tile < 3) {
                    g.setColor(tile == 1 ? 0xffffff : 0);
                    g.fillRect(atX, atY, 8, 8);
                } else if ((tile - 2) * 8 <= tiles.getHeight()) {
                    g.drawRegion(tiles, 0, (tile - 3) * 8, 8, 8, 0, atX, atY, 0);
                }
            }
        }
    }
}
