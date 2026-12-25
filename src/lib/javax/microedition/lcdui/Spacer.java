/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public class Spacer extends Item {
    private int width;
    private int height;

    public Spacer(int minWidth, int minHeight) {
        super(null);
        setMinimumSize(minWidth, minHeight);
    }

    public void setMinimumSize(int minWidth, int minHeight) {
        if (minWidth < 0 || minHeight < 0) {
            throw new IllegalArgumentException();
        }
        width = minWidth;
        height = minHeight;
        update();
    }

    public void setLabel(String label) {
        throw new IllegalStateException();
    }

    public void addCommand(Command c) {
        throw new IllegalStateException();
    }

    public void setDefaultCommand(Command c) {
        throw new IllegalStateException();
    }

    boolean wide() {
        return false;
    }

    int contentWidth(int most) {
        return width;
    }

    int contentHeight(int width) {
        return height;
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
    }
}
