/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import java.util.Vector;

public abstract class Item {
    public static final int LAYOUT_DEFAULT = 0;
    public static final int LAYOUT_LEFT = 1;
    public static final int LAYOUT_RIGHT = 2;
    public static final int LAYOUT_CENTER = 3;
    public static final int LAYOUT_TOP = 0x10;
    public static final int LAYOUT_BOTTOM = 0x20;
    public static final int LAYOUT_VCENTER = 0x30;
    public static final int LAYOUT_NEWLINE_BEFORE = 0x100;
    public static final int LAYOUT_NEWLINE_AFTER = 0x200;
    public static final int LAYOUT_SHRINK = 0x400;
    public static final int LAYOUT_EXPAND = 0x800;
    public static final int LAYOUT_VSHRINK = 0x1000;
    public static final int LAYOUT_VEXPAND = 0x2000;
    public static final int LAYOUT_2 = 0x4000;
    public static final int PLAIN = 0;
    public static final int HYPERLINK = 1;
    public static final int BUTTON = 2;

    private static final int LAYOUTS = 0x7f33;

    Form owner;          // null when it's in none
    private boolean inAlert;
    String label;
    int layout;
    int preferredWidth = -1;
    int preferredHeight = -1;
    final Vector commands = new Vector();
    Command standard;
    ItemCommandListener listener;

    // Where the form has put it
    int x;
    int y;
    int w;
    int h;

    Item(String label) {
        this.label = label;
    }

    // --- For the form

    // The content's size, without the label
    abstract int contentWidth(int most);

    abstract int contentHeight(int width);

    abstract void paintItem(Graphics g, int width, int height, boolean focused);

    // Whether it's as wide as the form
    boolean wide() {
        return true;
    }

    boolean focusable() {
        return !commands.isEmpty();
    }

    // True when the key was for it
    boolean keyIn(int key, boolean repeated) {
        return false;
    }

    void keyOut(int key) {
    }

    // Whether a keyboard can type into it
    boolean types() {
        return false;
    }

    boolean typedIn(char c) {
        return false;
    }

    void tappedAt(int x, int y) {
    }

    // From above, below or neither (Canvas.DOWN, UP or 0)
    void focusIn(int from) {
    }

    void focusOut() {
    }

    // The rows the focus is on in it
    int focusY() {
        return 0;
    }

    int focusHeight() {
        return h;
    }

    final int labelHeight(int width) {
        return label == null || label.length() == 0 ? 0 : Look.wrapped(null, Look.BOLD, label, 0, 0, width, Graphics.LEFT);
    }

    final int fullWidth(int most) {
        int content = preferredWidth >= 0 ? preferredWidth : contentWidth(most);
        int name = label == null ? 0 : Look.BOLD.stringWidth(label);
        content = content > name ? content : name;
        return content > most ? most : content;
    }

    final int fullHeight(int width) {
        return labelHeight(width) + (preferredHeight >= 0 ? preferredHeight : contentHeight(width));
    }

    final void paintFull(Graphics g, boolean focused) {
        int name = labelHeight(w);
        if (name > 0) {
            g.setColor(Look.INK);
            Look.wrapped(g, Look.BOLD, label, 0, 0, w, Graphics.LEFT);
        }
        g.translate(0, name);
        paintItem(g, w, h - name, focused);
        g.translate(0, -name);
    }

    void setInAlert(boolean in) {
        inAlert = in;
    }

    // What it shows has changed
    void update() {
        Form f = owner;
        if (f != null) {
            f.itemChanged();
        }
    }

    // The user has changed it
    void altered() {
        update();
        Form f = owner;
        if (f != null && f.states != null) {
            f.states.itemStateChanged(this);
        }
    }

    private void notAlert() {
        if (inAlert) {
            throw new IllegalStateException();
        }
    }

    // --- MIDP's

    public void setLabel(String label) {
        notAlert();
        this.label = label;
        update();
    }

    public String getLabel() {
        return label;
    }

    public int getLayout() {
        return layout;
    }

    public void setLayout(int layout) {
        notAlert();
        if ((layout & ~LAYOUTS) != 0) {
            throw new IllegalArgumentException();
        }
        this.layout = layout;
        update();
    }

    public void addCommand(Command c) {
        notAlert();
        if (c == null) {
            throw new NullPointerException();
        }
        if (!commands.contains(c)) {
            commands.addElement(c);
            update();
        }
    }

    public void removeCommand(Command c) {
        if (commands.removeElement(c)) {
            standard = standard == c ? null : standard;
            update();
        }
    }

    public void setItemCommandListener(ItemCommandListener l) {
        notAlert();
        listener = l;
    }

    public void setDefaultCommand(Command c) {
        notAlert();
        standard = c;
        if (c != null) {
            addCommand(c);
        }
    }

    public int getPreferredWidth() {
        return fullWidth(Display.PHONE.width - 4);
    }

    public int getPreferredHeight() {
        return fullHeight(getPreferredWidth());
    }

    public int getMinimumWidth() {
        return getPreferredWidth();
    }

    public int getMinimumHeight() {
        return getPreferredHeight();
    }

    public void setPreferredSize(int width, int height) {
        notAlert();
        if (width < -1 || height < -1) {
            throw new IllegalArgumentException();
        }
        preferredWidth = width;
        preferredHeight = height;
        update();
    }

    public void notifyStateChanged() {
        if (owner == null) {
            throw new IllegalStateException();
        }
        altered();
    }
}
