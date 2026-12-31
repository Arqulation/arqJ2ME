/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

// What GameCanvas needs of this package; not MIDP's
public abstract class GameScreen extends Canvas {
    private final Image picture = Image.createImage(Display.PHONE.width, Display.PHONE.height);
    private final boolean quiet;     // the game asks for the keys, and isn't told of the game ones
    private boolean asks;            // it has: some say they will and never do, and wait to be told

    protected GameScreen(boolean quiet) {
        this.quiet = quiet;
    }

    protected final Graphics newGraphics() {
        return picture.getGraphics();
    }

    protected final void paintPicture(Graphics g) {
        g.drawImage(picture, 0, 0, 0);
    }

    protected final void flush(int x, int y, int w, int h) {
        int right = wide();
        int bottom = high();
        if (x < 0) {
            w += x;
            x = 0;
        }
        if (y < 0) {
            h += y;
            y = 0;
        }
        w = w > right - x ? right - x : w;
        h = h > bottom - y ? bottom - y : h;
        if (w > 0 && h > 0) {
            Display.PHONE.flush(this, picture.pixels, picture.width, picture.height, x, y, w, h, x, y + top());
        }
    }

    protected final int keyStates() {
        asks = true;
        if (!Display.PHONE.isShown(this)) {
            return 0;
        }
        int keys = Display.PHONE.takeKeys();
        int states = 0;
        for (int key = 0; keys != 0; key++, keys >>>= 1) {
            if ((keys & 1) != 0) {
                int action = action(Phone.code(key));
                states |= action == 0 ? 0 : 1 << action;
            }
        }
        return states;
    }

    boolean keysWanted(int key) {
        return !quiet || !asks || action(Phone.code(key)) == 0;
    }
}
