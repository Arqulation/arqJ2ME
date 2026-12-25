/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public class StringItem extends Item {
    private String text;
    private Font font = Look.TEXT;
    private final int mode;

    public StringItem(String label, String text) {
        this(label, text, PLAIN);
    }

    public StringItem(String label, String text, int mode) {
        super(label);
        if (mode < PLAIN || mode > BUTTON) {
            throw new IllegalArgumentException();
        }
        this.text = text;
        this.mode = mode;
    }

    public String getText() {
        return text;
    }

    public void setText(String text) {
        this.text = text;
        update();
    }

    public int getAppearanceMode() {
        return mode;
    }

    public void setFont(Font font) {
        this.font = font == null ? Look.TEXT : font;
        update();
    }

    public Font getFont() {
        return font;
    }

    private int edge() {
        return mode == BUTTON ? 4 : 0;
    }

    boolean wide() {
        return (layout & LAYOUT_SHRINK) == 0 && mode != BUTTON;
    }

    int contentWidth(int most) {
        if (text == null) {
            return 0;
        }
        int widest = 0;
        int room = most - 2 * edge();
        for (int from = 0; from < text.length();) {
            int end = Look.lineEnd(font, text, from, room);
            int wide = font.substringWidth(text, from, end - from);
            widest = wide > widest ? wide : widest;
            from = Look.lineNext(text, end);
        }
        return widest + 2 * edge();
    }

    int contentHeight(int width) {
        return text == null || text.length() == 0 ? 0 : Look.wrapped(null, font, text, 0, 0, width - 2 * edge(), 0) + edge();
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        if (text == null) {
            return;
        }
        if (focused) {
            g.setColor(Look.CHOSEN);
            g.fillRect(0, 0, width, height);
        } else if (mode == BUTTON) {
            g.setColor(Look.EDGE);
            g.drawRect(0, 0, width - 1, height - 1);
        }
        g.setColor(focused ? Look.CHOSEN_INK : mode == HYPERLINK ? Look.CHOSEN : Look.INK);
        int way = layout & 3;
        Look.wrapped(g, font, text, edge(), edge() / 2, width - 2 * edge(),
                way == LAYOUT_CENTER ? Graphics.HCENTER : way == LAYOUT_RIGHT ? Graphics.RIGHT : Graphics.LEFT);
    }

    void tappedAt(int x, int y) {
        if (standard != null && owner != null) {
            owner.command(standard);
        }
    }
}
