/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui.game;

import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;

public class TiledLayer extends Layer {
    private final int columns;
    private final int rows;
    private final int[] cells;
    private Image image;
    private int tileWidth;
    private int tileHeight;
    private int tiles;
    private int across;
    private int[] animated = new int[4];
    private int animatedCount;

    public TiledLayer(int columns, int rows, Image image, int tileWidth, int tileHeight) {
        super(columns < 1 ? -1 : columns * tileWidth, rows < 1 ? -1 : rows * tileHeight);
        this.columns = columns;
        this.rows = rows;
        cells = new int[columns * rows];
        use(image, tileWidth, tileHeight);
    }

    private void use(Image image, int tileWidth, int tileHeight) {
        if (tileWidth < 1 || tileHeight < 1 || image.getWidth() % tileWidth != 0 || image.getHeight() % tileHeight != 0) {
            throw new IllegalArgumentException();
        }
        this.image = image;
        this.tileWidth = tileWidth;
        this.tileHeight = tileHeight;
        across = image.getWidth() / tileWidth;
        tiles = across * (image.getHeight() / tileHeight);
        width = columns * tileWidth;
        height = rows * tileHeight;
    }

    public void setStaticTileSet(Image image, int tileWidth, int tileHeight) {
        int before = tiles;
        use(image, tileWidth, tileHeight);
        if (tiles < before) {
            for (int i = 0; i < cells.length; i++) {
                cells[i] = 0;
            }
            animatedCount = 0;
        }
    }

    private void checkTile(int tile) {
        if (tile > tiles || tile < -animatedCount) {
            throw new IndexOutOfBoundsException();
        }
    }

    public int createAnimatedTile(int tile) {
        if (tile < 0 || tile > tiles) {
            throw new IndexOutOfBoundsException();
        }
        if (animatedCount == animated.length) {
            int[] more = new int[animated.length * 2];
            System.arraycopy(animated, 0, more, 0, animatedCount);
            animated = more;
        }
        animated[animatedCount++] = tile;
        return -animatedCount;
    }

    public void setAnimatedTile(int which, int tile) {
        if (tile < 0 || tile > tiles || which >= 0 || which < -animatedCount) {
            throw new IndexOutOfBoundsException();
        }
        animated[-which - 1] = tile;
    }

    public int getAnimatedTile(int which) {
        if (which >= 0 || which < -animatedCount) {
            throw new IndexOutOfBoundsException();
        }
        return animated[-which - 1];
    }

    private int cell(int column, int row) {
        if (column < 0 || column >= columns || row < 0 || row >= rows) {
            throw new IndexOutOfBoundsException();
        }
        return row * columns + column;
    }

    public void setCell(int column, int row, int tile) {
        checkTile(tile);
        cells[cell(column, row)] = tile;
    }

    public int getCell(int column, int row) {
        return cells[cell(column, row)];
    }

    public void fillCells(int column, int row, int width, int height, int tile) {
        if (width < 0 || height < 0) {
            throw new IllegalArgumentException();
        }
        if (column < 0 || row < 0 || column > columns - width || row > rows - height) {
            throw new IndexOutOfBoundsException();
        }
        checkTile(tile);
        for (int y = row; y < row + height; y++) {
            for (int x = column; x < column + width; x++) {
                cells[y * columns + x] = tile;
            }
        }
    }

    public final int getCellWidth() {
        return tileWidth;
    }

    public final int getCellHeight() {
        return tileHeight;
    }

    public final int getColumns() {
        return columns;
    }

    public final int getRows() {
        return rows;
    }

    // The tile a cell shows, 0 for none
    int tileAt(int column, int row) {
        int tile = cells[row * columns + column];
        return tile < 0 ? animated[-tile - 1] : tile;
    }

    // Whether the dot there, from its corner, is one a sprite can hit
    boolean opaque(int px, int py) {
        if (px < 0 || py < 0 || px >= width || py >= height) {
            return false;
        }
        int tile = tileAt(px / tileWidth, py / tileHeight) - 1;
        return tile >= 0 && Image.pixelsOf(image)[(tile / across * tileHeight + py % tileHeight) * image.getWidth()
                + tile % across * tileWidth + px % tileWidth] >>> 24 != 0;
    }

    public final void paint(Graphics g) {
        if (g == null) {
            throw new NullPointerException();
        }
        if (!visible) {
            return;
        }
        // The cells that are in the clip
        int left = g.getClipX() - x;
        int top = g.getClipY() - y;
        int right = left + g.getClipWidth();
        int bottom = top + g.getClipHeight();
        int c0 = left <= 0 ? 0 : left / tileWidth;
        int r0 = top <= 0 ? 0 : top / tileHeight;
        int c1 = right <= 0 ? 0 : (right + tileWidth - 1) / tileWidth;
        int r1 = bottom <= 0 ? 0 : (bottom + tileHeight - 1) / tileHeight;
        c1 = c1 > columns ? columns : c1;
        r1 = r1 > rows ? rows : r1;
        for (int r = r0; r < r1; r++) {
            for (int c = c0; c < c1; c++) {
                int tile = tileAt(c, r) - 1;
                if (tile >= 0) {
                    g.drawRegion(image, tile % across * tileWidth, tile / across * tileHeight, tileWidth, tileHeight, 0,
                            x + c * tileWidth, y + r * tileHeight, 0);
                }
            }
        }
    }
}
