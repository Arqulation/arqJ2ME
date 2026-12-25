/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

// What the phone draws itself: longer than the screen when it has to be, and scrolled
public abstract class Screen extends Displayable {
    int scroll;
    private int touchY;
    private boolean dragged;

    Screen() {
    }

    // How high everything on it is
    abstract int contentHeight();

    // From its own top, whatever's scrolled
    abstract void paintScreen(Graphics g, int width);

    // Touched there and let go
    void tapped(int x, int y) {
    }

    // The screen moves so these rows can be seen
    void reveal(int y, int h) {
        int room = getHeight();
        if (y + h > scroll + room) {
            scroll = y + h - room;
        }
        if (y < scroll) {
            scroll = y;
        }
    }

    // False when it's at the end already
    boolean scrollBy(int rows) {
        int most = contentHeight() - getHeight();
        int to = scroll + rows;
        to = to > most ? most : to;
        to = to < 0 ? 0 : to;
        if (to == scroll) {
            return false;
        }
        scroll = to;
        changed();
        return true;
    }

    void keyDown(int key, boolean repeated) {
        if (key == Phone.UP || key == Phone.DOWN) {
            scrollBy(key == Phone.UP ? -2 * Look.TEXT.getHeight() : 2 * Look.TEXT.getHeight());
        }
    }

    void touched(int type, int x, int y) {
        if (type == Phone.TOUCH) {
            touchY = y;
            dragged = false;
        } else if (type == Phone.DRAG) {
            if (dragged || y - touchY > 6 || touchY - y > 6) {
                dragged = true;
                scrollBy(touchY - y);
                touchY = y;
            }
        } else if (!dragged) {
            tapped(x, y + scroll);
        }
    }

    void paintContent(Graphics g) {
        int w = getWidth();
        int h = getHeight();
        g.setColor(Look.PAPER);
        g.fillRect(0, 0, w, h);
        int all = contentHeight();
        if (scroll > 0 && scroll > all - h) {
            scroll = all > h ? all - h : 0;
        }
        g.translate(0, -scroll);
        paintScreen(g, w - 4);
        g.translate(0, scroll);
        if (all > h) {
            int bar = h * h / all;
            bar = bar < 6 ? 6 : bar;
            g.setColor(Look.DIM);
            g.fillRect(w - 2, (h - bar) * scroll / (all - h), 2, bar);
        }
    }
}
