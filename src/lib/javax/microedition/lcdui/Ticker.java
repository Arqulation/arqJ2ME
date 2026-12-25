/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public class Ticker {
    private String text;
    private int at;

    public Ticker(String text) {
        setString(text);
    }

    public void setString(String text) {
        if (text == null) {
            throw new NullPointerException();
        }
        this.text = text.replace('\n', ' ');
        at = 0;
    }

    public String getString() {
        return text;
    }

    void move() {
        at += 3;
    }

    void paint(Graphics g, int y, int width) {
        int all = Look.SMALL.stringWidth(text) + width;
        g.drawString(text, width - at % all, y, 0);
    }
}
