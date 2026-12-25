/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

public class TextField extends Item {
    public static final int ANY = 0;
    public static final int EMAILADDR = 1;
    public static final int NUMERIC = 2;
    public static final int PHONENUMBER = 3;
    public static final int URL = 4;
    public static final int DECIMAL = 5;
    public static final int PASSWORD = 0x10000;
    public static final int UNEDITABLE = 0x20000;
    public static final int SENSITIVE = 0x40000;
    public static final int NON_PREDICTIVE = 0x80000;
    public static final int INITIAL_CAPS_WORD = 0x100000;
    public static final int INITIAL_CAPS_SENTENCE = 0x200000;
    public static final int CONSTRAINT_MASK = 0xffff;

    // What each key gives, one press after the other
    private static final String[] LETTERS = {
        " 0", ".,?!'\"1-()@/:_", "abc2", "def3", "ghi4", "jkl5", "mno6", "pqrs7", "tuv8", "wxyz9"
    };
    private static final int NEXT = 900;      // ms after which the same key starts a new letter

    private final StringBuffer text = new StringBuffer();
    private int most;
    private int constraints;
    private int caret;
    private int kind;           // what the keys give: 0 Abc, 1 abc, 2 ABC, 3 123
    private int tapKey = -1;
    private int taps;
    private long tapAt;
    TextBox box;                // when it's a text box's, not on a form

    public TextField(String label, String text, int maxSize, int constraints) {
        super(label);
        if (maxSize <= 0) {
            throw new IllegalArgumentException();
        }
        most = maxSize;
        setConstraints(constraints);
        setString(text);
    }

    void update() {
        if (box != null) {
            box.changed();
        } else {
            super.update();
        }
    }

    // --- MIDP's

    public String getString() {
        return text.toString();
    }

    // Whether the text is one the constraints allow
    private boolean allowed(String s) {
        int kind = constraints & CONSTRAINT_MASK;
        if (kind != NUMERIC && kind != DECIMAL) {
            return true;
        }
        boolean point = false;
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c == '.' && kind == DECIMAL && !point) {
                point = true;
            } else if ((c < '0' || c > '9') && (c != '-' || i > 0)) {
                return false;
            }
        }
        return true;
    }

    private void change(String to, int at) {
        if (to.length() > most || !allowed(to)) {
            throw new IllegalArgumentException();
        }
        text.setLength(0);
        text.append(to);
        caret = at < 0 ? 0 : at > to.length() ? to.length() : at;
        update();
    }

    public void setString(String s) {
        s = s == null ? "" : s;
        change(s, s.length());
    }

    public int getChars(char[] into) {
        if (into.length < text.length()) {
            throw new ArrayIndexOutOfBoundsException();
        }
        text.getChars(0, text.length(), into, 0);
        return text.length();
    }

    public void setChars(char[] from, int offset, int count) {
        setString(from == null ? null : new String(from, offset, count));
    }

    public void insert(String s, int at) {
        at = at < 0 ? 0 : at > text.length() ? text.length() : at;
        String now = text.toString();
        change(now.substring(0, at) + s + now.substring(at), at <= caret ? caret + s.length() : caret);
    }

    public void insert(char[] from, int offset, int count, int at) {
        insert(new String(from, offset, count), at);
    }

    public void delete(int at, int count) {
        if (at < 0 || count < 0 || at > text.length() - count) {
            throw new StringIndexOutOfBoundsException();
        }
        String now = text.toString();
        change(now.substring(0, at) + now.substring(at + count), caret > at + count ? caret - count : caret > at ? at : caret);
    }

    public int getMaxSize() {
        return most;
    }

    public int setMaxSize(int maxSize) {
        if (maxSize <= 0) {
            throw new IllegalArgumentException();
        }
        most = maxSize;
        if (text.length() > most) {
            setString(getString().substring(0, most));
        }
        return most;
    }

    public int size() {
        return text.length();
    }

    public int getCaretPosition() {
        return caret;
    }

    public void setConstraints(int constraints) {
        if ((constraints & CONSTRAINT_MASK) > DECIMAL) {
            throw new IllegalArgumentException();
        }
        this.constraints = constraints;
        int only = constraints & CONSTRAINT_MASK;
        kind = digitsOnly() ? 3 : only == EMAILADDR || only == URL ? 1 : 0;
        if (!allowed(text.toString())) {
            text.setLength(0);
            caret = 0;
        }
        update();
    }

    public int getConstraints() {
        return constraints;
    }

    public void setInitialInputMode(String subset) {
    }

    // --- Typing

    private boolean digitsOnly() {
        int only = constraints & CONSTRAINT_MASK;
        return only == NUMERIC || only == DECIMAL || only == PHONENUMBER;
    }

    private boolean edit(String s, boolean replaces) {
        int from = replaces ? caret - 1 : caret;
        String now = text.toString();
        String to = now.substring(0, from) + s + now.substring(caret);
        if ((constraints & UNEDITABLE) != 0 || to.length() > most || !allowed(to)) {
            return false;
        }
        change(to, from + s.length());
        return true;
    }

    private boolean digit(int key, boolean repeated) {
        if (kind == 3) {
            tapKey = -1;
            return repeated || edit(String.valueOf((char) ('0' + key)), false);
        }
        long now = System.currentTimeMillis();
        String letters = LETTERS[key];
        boolean again = tapKey == key && now - tapAt < NEXT && caret > 0;
        taps = again ? (taps + 1) % letters.length() : 0;
        char c = letters.charAt(repeated ? letters.length() - 1 : taps);
        int before = caret - (again ? 1 : 0);
        boolean first = before == 0 || (before > 1 && text.charAt(before - 1) == ' ' && ".!?".indexOf(text.charAt(before - 2)) >= 0);
        if (kind == 2 || (kind == 0 && first)) {
            c = Character.toUpperCase(c);
        }
        if (edit(String.valueOf(c), again)) {
            tapKey = key;
            tapAt = now;
        }
        return true;
    }

    boolean keyIn(int key, boolean repeated) {
        if (key < 10) {
            boolean changed = digit(key, repeated);
            if (changed) {
                altered();
            }
            return true;
        }
        tapKey = -1;
        switch (key) {
            case Phone.LEFT:
            case Phone.RIGHT:
                int to = caret + (key == Phone.LEFT ? -1 : 1);
                if (to >= 0 && to <= text.length()) {
                    caret = to;
                    update();
                }
                return true;
            case Phone.CLEAR:
                if (caret > 0 && edit("", true)) {
                    altered();
                }
                return true;
            case Phone.POUND:
                if (!repeated && !digitsOnly()) {
                    kind = (kind + 1) % 4;
                    update();
                }
                return true;
            case Phone.STAR:
                String s = !digitsOnly() ? " " : (constraints & CONSTRAINT_MASK) == DECIMAL && text.toString().indexOf('.') < 0 ? "." : "-";
                if (!repeated && edit(s, false)) {
                    altered();
                }
                return true;
            default:
                return false;
        }
    }

    boolean types() {
        return (constraints & UNEDITABLE) == 0;
    }

    boolean typedIn(char c) {
        tapKey = -1;
        if (c == 8 ? caret > 0 && edit("", true) : (c == '\n' ? box != null : c >= ' ') && edit(String.valueOf(c), false)) {
            altered();
            return true;
        }
        return false;
    }

    // --- On the screen

    private static final int EDGE = 3;

    private String shown() {
        if ((constraints & PASSWORD) == 0) {
            return text.toString();
        }
        char[] stars = new char[text.length()];
        for (int i = 0; i < stars.length; i++) {
            stars[i] = '*';
        }
        return new String(stars);
    }

    boolean focusable() {
        return true;
    }

    int contentWidth(int most) {
        return most;
    }

    int contentHeight(int width) {
        int text = Look.wrapped(null, Look.TEXT, shown() + "|", 0, 0, width - 2 * EDGE, 0);
        return text + 2 * EDGE + (kindShown() ? Look.SMALL.getHeight() : 0);
    }

    private boolean kindShown() {
        return box != null && (constraints & UNEDITABLE) == 0;
    }

    private int caretY() {
        String s = shown();
        int y = 0;
        for (int from = 0; from < s.length();) {
            int end = Look.lineEnd(Look.TEXT, s, from, w - 2 * EDGE);
            int next = Look.lineNext(s, end);
            if (caret < next || next >= s.length()) {
                break;
            }
            y += Look.TEXT.getHeight();
            from = next;
        }
        return y;
    }

    int focusY() {
        return labelHeight(w) + caretY();
    }

    int focusHeight() {
        return Look.TEXT.getHeight() + 2 * EDGE;
    }

    private static final String[] KINDS = { "Abc", "abc", "ABC", "123" };

    void paintItem(Graphics g, int width, int height, boolean focused) {
        int foot = kindShown() ? Look.SMALL.getHeight() : 0;
        g.setColor(0xffffff);
        g.fillRect(0, 0, width, height - foot);
        g.setColor(focused ? Look.CHOSEN : Look.EDGE);
        g.drawRect(0, 0, width - 1, height - 1 - foot);
        String s = shown();
        g.setColor(Look.INK);
        Look.wrapped(g, Look.TEXT, s, EDGE, EDGE, width - 2 * EDGE, Graphics.LEFT);
        if (focused && (constraints & UNEDITABLE) == 0) {
            int from = 0;
            int y = EDGE;
            for (;;) {
                int end = Look.lineEnd(Look.TEXT, s, from, width - 2 * EDGE);
                int next = Look.lineNext(s, end);
                if (caret < next || next >= s.length()) {
                    break;
                }
                from = next;
                y += Look.TEXT.getHeight();
            }
            int x = EDGE + Look.TEXT.substringWidth(s, from, caret - from);
            g.setColor(Look.CHOSEN);
            g.fillRect(x, y, 1, Look.TEXT.getHeight());
        }
        if (foot > 0) {
            g.setColor(Look.DIM);
            g.setFont(Look.SMALL);
            g.drawString(KINDS[kind] + "  (# changes)  " + text.length() + "/" + most, EDGE, height, Graphics.BOTTOM | Graphics.LEFT);
        }
    }
}
