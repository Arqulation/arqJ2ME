/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.KeyTaker;
import arq.Phone;
import java.util.Vector;

public class Form extends Screen {
    private final Vector items = new Vector();
    ItemStateListener states;
    private Item focus;
    private boolean placed;      // the items' places are as they should be
    private int high;

    public Form(String title) {
        setTitle(title);
    }

    public Form(String title, Item[] items) {
        this(title);
        for (int i = 0; items != null && i < items.length; i++) {
            append(items[i]);
        }
    }

    private Item own(Item item) {
        if (item.owner != null) {
            throw new IllegalStateException();
        }
        item.owner = this;
        return item;
    }

    public int append(Item item) {
        items.addElement(own(item));
        itemChanged();
        return items.size() - 1;
    }

    public int append(String text) {
        if (text == null) {
            throw new NullPointerException();
        }
        return append(new StringItem(null, text));
    }

    public int append(Image image) {
        if (image == null) {
            throw new NullPointerException();
        }
        return append(new ImageItem(null, image, Item.LAYOUT_DEFAULT, null));
    }

    public void insert(int at, Item item) {
        if (at < 0 || at > items.size()) {
            throw new IndexOutOfBoundsException();
        }
        items.insertElementAt(own(item), at);
        itemChanged();
    }

    private void drop(Item item) {
        item.owner = null;
        if (focus == item) {
            focus = null;
        }
    }

    public void delete(int at) {
        Item item = get(at);
        items.removeElementAt(at);
        drop(item);
        itemChanged();
    }

    public void deleteAll() {
        for (int i = 0; i < items.size(); i++) {
            drop(get(i));
        }
        items.removeAllElements();
        scroll = 0;
        itemChanged();
    }

    public void set(int at, Item item) {
        Item old = get(at);
        if (old != item) {
            own(item);
            drop(old);
            items.setElementAt(item, at);
            itemChanged();
        }
    }

    public Item get(int at) {
        if (at < 0 || at >= items.size()) {
            throw new IndexOutOfBoundsException();
        }
        return (Item) items.elementAt(at);
    }

    public void setItemStateListener(ItemStateListener l) {
        states = l;
    }

    public int size() {
        return items.size();
    }

    // --- Places

    void itemChanged() {
        placed = false;
        changed();
    }

    // A row of them that ends before last
    private int row(int first, int last, int used, int width, int y) {
        int tall = 0;
        for (int i = first; i < last; i++) {
            Item item = get(i);
            tall = item.h > tall ? item.h : tall;
        }
        int x = 1;
        if (first < last) {
            int way = get(first).layout & 3;
            x += way == Item.LAYOUT_CENTER ? (width - used) / 2 : way == Item.LAYOUT_RIGHT ? width - used : 0;
        }
        for (int i = first; i < last; i++) {
            Item item = get(i);
            int up = item.layout & 0x30;
            item.x = x;
            item.y = y + (up == Item.LAYOUT_TOP ? 0 : up == Item.LAYOUT_VCENTER ? (tall - item.h) / 2 : tall - item.h);
            x += item.w;
        }
        return y + tall + (tall > 0 ? 2 : 0);
    }

    private void place() {
        if (placed) {
            return;
        }
        placed = true;
        int width = wide() - 4;
        int y = 1;
        int first = 0;
        int used = 0;
        boolean ends = false;
        int count = items.size();
        for (int i = 0; i < count; i++) {
            Item item = get(i);
            boolean alone = item.wide();
            item.w = alone ? width : item.fullWidth(width);
            item.h = item.fullHeight(item.w);
            boolean next = alone || ends || used + item.w > width || (item.layout & Item.LAYOUT_NEWLINE_BEFORE) != 0
                    || (i > first && (item.layout & 3) != (get(first).layout & 3));
            if (next && i > first) {
                y = row(first, i, used, width, y);
                first = i;
                used = 0;
            }
            used += item.w;
            ends = alone || (item.layout & Item.LAYOUT_NEWLINE_AFTER) != 0;
        }
        high = row(first, count, used, width, y);
        if (focus == null) {
            for (int i = 0; i < count && focus == null; i++) {
                if (get(i).focusable()) {
                    focus = get(i);
                    focus.focusIn(0);
                }
            }
        }
    }

    int contentHeight() {
        place();
        return high;
    }

    void settle() {
        placed = false;
        super.settle();
    }

    void paintScreen(Graphics g, int width) {
        place();
        int top = g.getClipY();
        int bottom = top + g.getClipHeight();
        for (int i = 0; i < items.size(); i++) {
            Item item = get(i);
            if (item.y >= bottom || item.y + item.h <= top) {
                continue;
            }
            int cx = g.getClipX();
            int cw = g.getClipWidth();
            g.translate(item.x, item.y);
            g.clipRect(0, 0, item.w, item.h);
            item.paintFull(g, item == focus);
            g.translate(-item.x, -item.y);
            g.setStrokeStyle(Graphics.SOLID);
            g.setClip(cx, top, cw, bottom - top);
        }
    }

    // --- The focus

    void focus(Item item) {
        focusOn(item, 0);
    }

    private void focusOn(Item item, int from) {
        if (focus != item) {
            if (focus != null) {
                focus.focusOut();
            }
            focus = item;
            item.focusIn(from);
        }
        show();
    }

    private void show() {
        contentHeight();
        if (focus != null) {
            reveal(focus.y + focus.focusY(), focus.focusHeight());
        }
        changed();
    }

    private boolean move(boolean down) {
        int room = high();
        int at = focus == null ? (down ? -1 : items.size()) : items.indexOf(focus);
        for (int i = at + (down ? 1 : -1); i >= 0 && i < items.size(); i += down ? 1 : -1) {
            Item item = get(i);
            if (item.focusable()) {
                // Not past text that hasn't been read
                boolean near = down ? item.y < scroll + room + room / 2 : item.y + item.h > scroll - room / 2;
                if (near) {
                    focusOn(item, down ? Canvas.DOWN : Canvas.UP);
                    return true;
                }
                return false;
            }
        }
        return false;
    }

    void keyDown(int key, boolean repeated) {
        if (this instanceof KeyTaker && ((KeyTaker) this).takes(Phone.code(key))) {
            return;
        }
        contentHeight();
        Item item = focus;
        if (item != null && item.keyIn(key, repeated)) {
            if (focus == item) {
                show();
            }
            return;
        }
        if (key == Phone.UP || key == Phone.DOWN) {
            if (!move(key == Phone.DOWN)) {
                super.keyDown(key, repeated);
            }
        } else if (key == Phone.FIRE && item != null && item.standard != null && !repeated) {
            command(item.standard);
        }
    }

    void keyUp(int key) {
        if (focus != null) {
            focus.keyOut(key);
        }
    }

    boolean types() {
        return focus != null && focus.types();
    }

    void typed(char c) {
        if (focus != null && focus.typedIn(c)) {
            show();
        }
    }

    void tapped(int x, int y) {
        contentHeight();
        for (int i = 0; i < items.size(); i++) {
            Item item = get(i);
            if (item.focusable() && x >= item.x && x < item.x + item.w && y >= item.y && y < item.y + item.h) {
                focusOn(item, 0);
                item.tappedAt(x - item.x, y - item.y - item.labelHeight(item.w));
                return;
            }
        }
    }

    // --- Commands: the focused item's come after the form's

    Vector present() {
        if (focus == null || focus.commands.isEmpty()) {
            return commands;
        }
        Vector all = new Vector();
        for (int i = 0; i < focus.commands.size(); i++) {
            all.addElement(focus.commands.elementAt(i));
        }
        for (int i = 0; i < commands.size(); i++) {
            all.addElement(commands.elementAt(i));
        }
        return all;
    }

    boolean softEmpty() {
        if (!commands.isEmpty()) {
            return false;
        }
        for (int i = 0; i < items.size(); i++) {
            if (!get(i).commands.isEmpty()) {
                return false;
            }
        }
        return true;
    }

    void command(Command c) {
        Item item = focus;
        if (item != null && item.commands.contains(c)) {
            if (item.listener != null) {
                item.listener.commandAction(c, item);
            }
        } else {
            act(c);
        }
    }
}
