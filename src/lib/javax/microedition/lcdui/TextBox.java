/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

public class TextBox extends Screen {
    private final TextField field;

    public TextBox(String title, String text, int maxSize, int constraints) {
        field = new TextField(null, text, maxSize, constraints);
        field.box = this;
        setTitle(title);
    }

    public String getString() {
        return field.getString();
    }

    public void setString(String text) {
        field.setString(text);
    }

    public int getChars(char[] into) {
        return field.getChars(into);
    }

    public void setChars(char[] from, int offset, int count) {
        field.setChars(from, offset, count);
    }

    public void insert(String text, int at) {
        field.insert(text, at);
    }

    public void insert(char[] from, int offset, int count, int at) {
        field.insert(from, offset, count, at);
    }

    public void delete(int at, int count) {
        field.delete(at, count);
    }

    public int getMaxSize() {
        return field.getMaxSize();
    }

    public int setMaxSize(int maxSize) {
        return field.setMaxSize(maxSize);
    }

    public int size() {
        return field.size();
    }

    public int getCaretPosition() {
        return field.getCaretPosition();
    }

    public void setConstraints(int constraints) {
        field.setConstraints(constraints);
    }

    public int getConstraints() {
        return field.getConstraints();
    }

    public void setInitialInputMode(String subset) {
    }

    int contentHeight() {
        return field.contentHeight(getWidth() - 4);
    }

    void paintScreen(Graphics g, int width) {
        field.w = width;
        field.h = contentHeight();
        field.paintItem(g, width, field.h, true);
    }

    private void show() {
        field.w = getWidth() - 4;
        reveal(field.focusY(), field.focusHeight());
        changed();
    }

    void keyDown(int key, boolean repeated) {
        if (field.keyIn(key, repeated)) {
            show();
        } else {
            super.keyDown(key, repeated);
        }
    }

    boolean types() {
        return field.types();
    }

    void typed(char c) {
        if (field.typedIn(c)) {
            show();
        }
    }
}
