/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

public abstract class CustomItem extends Item {
    protected static final int TRAVERSE_HORIZONTAL = 1;
    protected static final int TRAVERSE_VERTICAL = 2;
    protected static final int KEY_PRESS = 4;
    protected static final int KEY_RELEASE = 8;
    protected static final int KEY_REPEAT = 16;
    protected static final int POINTER_PRESS = 32;
    protected static final int POINTER_RELEASE = 64;
    protected static final int POINTER_DRAG = 128;
    protected static final int NONE = 0;

    private boolean inside;      // the focus moves in it
    private int lastWidth = -1;
    private int lastHeight = -1;

    protected CustomItem(String label) {
        super(label);
    }

    public int getGameAction(int code) {
        return KEYS.getGameAction(code);
    }

    private static final class Keys extends Canvas {
        protected void paint(Graphics g) {
        }
    }

    private static final Canvas KEYS = new Keys();

    protected final int getInteractionModes() {
        return 255;
    }

    protected abstract int getMinContentWidth();

    protected abstract int getMinContentHeight();

    protected abstract int getPrefContentWidth(int height);

    protected abstract int getPrefContentHeight(int width);

    protected abstract void paint(Graphics g, int w, int h);

    protected void sizeChanged(int w, int h) {
    }

    protected final void invalidate() {
        update();
    }

    protected final void repaint() {
        if (owner != null) {
            owner.changed();
        }
    }

    protected final void repaint(int x, int y, int w, int h) {
        repaint();
    }

    protected boolean traverse(int way, int width, int height, int[] rect) {
        return false;
    }

    protected void traverseOut() {
    }

    protected void keyPressed(int code) {
    }

    protected void keyReleased(int code) {
    }

    protected void keyRepeated(int code) {
    }

    protected void pointerPressed(int x, int y) {
    }

    protected void pointerReleased(int x, int y) {
    }

    protected void pointerDragged(int x, int y) {
    }

    protected void showNotify() {
    }

    protected void hideNotify() {
    }

    boolean wide() {
        return (layout & LAYOUT_EXPAND) != 0;
    }

    boolean focusable() {
        return true;
    }

    int contentWidth(int most) {
        return getPrefContentWidth(preferredHeight);
    }

    int contentHeight(int width) {
        return getPrefContentHeight(width);
    }

    private boolean travel(int way) {
        int[] rect = { 0, 0, w, h };
        return traverse(way, Display.PHONE.width, Display.PHONE.height, rect);
    }

    void focusIn(int from) {
        inside = travel(from);
    }

    void focusOut() {
        inside = false;
        traverseOut();
    }

    boolean keyIn(int key, boolean repeated) {
        if (key >= Phone.UP && key <= Phone.RIGHT) {
            int way = KEYS.getGameAction(Phone.code(key));
            inside = inside && travel(way);
            return inside;
        }
        if (repeated) {
            keyRepeated(Phone.code(key));
        } else {
            keyPressed(Phone.code(key));
        }
        return standard == null;
    }

    void keyOut(int key) {
        if (key < Phone.UP || key > Phone.RIGHT) {
            keyReleased(Phone.code(key));
        }
    }

    void tappedAt(int x, int y) {
        pointerPressed(x, y);
        pointerReleased(x, y);
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        if (width != lastWidth || height != lastHeight) {
            lastWidth = width;
            lastHeight = height;
            sizeChanged(width, height);
        }
        int color = g.getColor();
        Font font = g.getFont();
        int x = g.getTranslateX();
        int y = g.getTranslateY();
        g.setColor(0);
        g.setFont(null);
        paint(g, width, height);
        g.translate(x - g.getTranslateX(), y - g.getTranslateY());
        g.setColor(color);
        g.setFont(font);
    }
}
