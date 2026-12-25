/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;
import java.util.Vector;

public class ChoiceGroup extends Item implements Choice {
    // One of the choices
    private static final class Entry {
        String text;
        Image image;
        Font font;
        boolean chosen;
    }

    private final int type;
    private final Vector entries = new Vector();
    private int policy;
    int at;                 // the one the user is on
    List list;              // when it's a list's, not on a form

    public ChoiceGroup(String label, int choiceType) {
        this(label, choiceType, false);
    }

    ChoiceGroup(String label, int choiceType, boolean inList) {
        super(label);
        if (choiceType < EXCLUSIVE || choiceType > POPUP || choiceType == (inList ? POPUP : IMPLICIT)) {
            throw new IllegalArgumentException();
        }
        type = choiceType;
    }

    public ChoiceGroup(String label, int choiceType, String[] texts, Image[] images) {
        this(label, choiceType);
        appendAll(texts, images);
    }

    void appendAll(String[] texts, Image[] images) {
        if (images != null && images.length != texts.length) {
            throw new IllegalArgumentException();
        }
        for (int i = 0; i < texts.length; i++) {
            append(texts[i], images == null ? null : images[i]);
        }
    }

    private Entry entry(int n) {
        if (n < 0 || n >= entries.size()) {
            throw new IndexOutOfBoundsException();
        }
        return (Entry) entries.elementAt(n);
    }

    void update() {
        if (list != null) {
            list.changed();
        } else {
            super.update();
        }
    }

    public int size() {
        return entries.size();
    }

    public String getString(int n) {
        return entry(n).text;
    }

    public Image getImage(int n) {
        return entry(n).image;
    }

    public int append(String text, Image image) {
        insert(entries.size(), text, image);
        return entries.size() - 1;
    }

    public void insert(int n, String text, Image image) {
        if (n < 0 || n > entries.size()) {
            throw new IndexOutOfBoundsException();
        }
        if (text == null) {
            throw new NullPointerException();
        }
        Entry e = new Entry();
        e.text = text;
        e.image = image;
        e.chosen = type != MULTIPLE && entries.isEmpty();
        entries.insertElementAt(e, n);
        if (n <= at && entries.size() > 1) {
            at++;
        }
        update();
    }

    public void delete(int n) {
        boolean chosen = entry(n).chosen;
        entries.removeElementAt(n);
        if (at > n || at >= entries.size()) {
            at = at > 0 ? at - 1 : 0;
        }
        if (chosen && type != MULTIPLE && entries.size() > 0) {
            entry(n < entries.size() ? n : n - 1).chosen = true;
        }
        update();
    }

    public void deleteAll() {
        entries.removeAllElements();
        at = 0;
        update();
    }

    public void set(int n, String text, Image image) {
        if (text == null) {
            throw new NullPointerException();
        }
        Entry e = entry(n);
        e.text = text;
        e.image = image;
        update();
    }

    public boolean isSelected(int n) {
        return type == IMPLICIT ? entry(n) != null && n == at : entry(n).chosen;
    }

    public int getSelectedIndex() {
        if (type == IMPLICIT) {
            return entries.isEmpty() ? -1 : at;
        }
        for (int i = 0; type != MULTIPLE && i < entries.size(); i++) {
            if (entry(i).chosen) {
                return i;
            }
        }
        return -1;
    }

    public int getSelectedFlags(boolean[] into) {
        if (into.length < entries.size()) {
            throw new IllegalArgumentException();
        }
        int count = 0;
        for (int i = 0; i < into.length; i++) {
            into[i] = i < entries.size() && isSelected(i);
            count += into[i] ? 1 : 0;
        }
        return count;
    }

    public void setSelectedIndex(int n, boolean selected) {
        Entry e = entry(n);
        if (type == MULTIPLE) {
            e.chosen = selected;
        } else if (selected) {
            only(n);
            at = n;
        }
        update();
    }

    private void only(int n) {
        for (int i = 0; i < entries.size(); i++) {
            entry(i).chosen = i == n;
        }
    }

    public void setSelectedFlags(boolean[] selected) {
        if (selected.length < entries.size()) {
            throw new IllegalArgumentException();
        }
        int first = -1;
        for (int i = 0; i < entries.size(); i++) {
            first = first < 0 && selected[i] ? i : first;
            if (type == MULTIPLE) {
                entry(i).chosen = selected[i];
            }
        }
        if (type != MULTIPLE && entries.size() > 0) {
            first = first < 0 ? 0 : first;
            only(first);
            at = first;
        }
        update();
    }

    public void setFitPolicy(int policy) {
        if (policy < TEXT_WRAP_DEFAULT || policy > TEXT_WRAP_OFF) {
            throw new IllegalArgumentException();
        }
        this.policy = policy;
        update();
    }

    public int getFitPolicy() {
        return policy;
    }

    public void setFont(int n, Font font) {
        entry(n).font = font;
        update();
    }

    public Font getFont(int n) {
        Entry e = entry(n);
        return e.font == null ? Look.TEXT : e.font;
    }

    // --- On the screen

    private static final int EDGE = 2;

    private int mark() {
        return type == IMPLICIT ? 0 : Look.TEXT.getHeight() * 2 / 3 + 4;
    }

    private int left(Entry e) {
        return EDGE + mark() + (e.image == null ? 0 : e.image.width + 3);
    }

    private int rowHeight(int n, int width) {
        Entry e = entry(n);
        Font f = getFont(n);
        int text = policy == TEXT_WRAP_OFF ? f.getHeight() : Look.wrapped(null, f, e.text, 0, 0, width - left(e) - EDGE, 0);
        text = text < f.getHeight() ? f.getHeight() : text;
        return (e.image != null && e.image.height > text ? e.image.height : text) + EDGE;
    }

    private int rowY(int n, int width) {
        int y = 0;
        for (int i = 0; type != POPUP && i < n; i++) {
            y += rowHeight(i, width);
        }
        return y;
    }

    boolean focusable() {
        return !entries.isEmpty() || super.focusable();
    }

    int contentWidth(int most) {
        return most;
    }

    int contentHeight(int width) {
        return entries.isEmpty() ? 0 : type == POPUP ? rowHeight(shownEntry(), width) + EDGE : rowY(entries.size(), width);
    }

    private int shownEntry() {
        int n = getSelectedIndex();
        return n < 0 ? 0 : n;
    }

    int focusY() {
        return labelHeight(w) + (at < entries.size() ? rowY(at, w) : 0);
    }

    int focusHeight() {
        return at < entries.size() ? rowHeight(at, w) : 0;
    }

    void focusIn(int from) {
        if (from != 0 && type != POPUP) {
            at = from == Canvas.UP && !entries.isEmpty() ? entries.size() - 1 : 0;
        }
    }

    boolean step(boolean down, boolean around) {
        int n = entries.size();
        int to = at + (down ? 1 : -1);
        if (n == 0 || (!around && (to < 0 || to >= n))) {
            return false;
        }
        at = (to + n) % n;
        update();
        return true;
    }

    void pick() {
        if (entries.isEmpty()) {
            return;
        }
        if (type == MULTIPLE) {
            entry(at).chosen = !entry(at).chosen;
            altered();
        } else if (!entry(at).chosen) {
            only(at);
            altered();
        }
    }

    boolean keyIn(int key, boolean repeated) {
        if (type == POPUP) {
            if (key == Phone.LEFT || key == Phone.RIGHT || key == Phone.FIRE) {
                at = shownEntry();
                if (step(key != Phone.LEFT, true)) {
                    pick();
                }
                return true;
            }
            return false;
        }
        if (key == Phone.UP || key == Phone.DOWN) {
            return step(key == Phone.DOWN, false);
        }
        if (key == Phone.FIRE && !repeated && standard == null) {
            pick();
            return true;
        }
        return false;
    }

    // The choice at that height, -1 for none
    int entryAt(int y, int width) {
        for (int i = 0; i < entries.size(); i++) {
            int high = rowHeight(i, width);
            if (y >= 0 && y < high) {
                return i;
            }
            y -= high;
        }
        return -1;
    }

    void tappedAt(int x, int y) {
        if (type == POPUP) {
            keyIn(Phone.RIGHT, false);
            return;
        }
        int n = entryAt(y, w);
        if (n >= 0) {
            at = n;
            pick();
            update();
        }
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        if (entries.isEmpty()) {
            return;
        }
        if (type == POPUP) {
            paintRow(g, shownEntry(), 0, width, focused);
            g.setColor(Look.EDGE);
            g.drawRect(0, 0, width - 1, height - 1);
            return;
        }
        int top = g.getClipY();
        int bottom = top + g.getClipHeight();
        int y = 0;
        for (int i = 0; i < entries.size() && y < bottom; i++) {
            int high = rowHeight(i, width);
            if (y + high > top) {
                paintRow(g, i, y, width, focused && i == at);
            }
            y += high;
        }
    }

    private void paintRow(Graphics g, int n, int y, int width, boolean focused) {
        Entry e = entry(n);
        Font f = getFont(n);
        int high = rowHeight(n, width);
        if (focused) {
            g.setColor(Look.CHOSEN);
            g.fillRect(0, y, width, high);
        }
        int ink = focused ? Look.CHOSEN_INK : Look.INK;
        int mark = mark();
        if (mark > 0) {
            int size = mark - 5;
            int my = y + (high - size) / 2;
            g.setColor(ink);
            if (type == MULTIPLE) {
                g.drawRect(EDGE, my, size, size);
                if (e.chosen) {
                    g.fillRect(EDGE + 2, my + 2, size - 3, size - 3);
                }
            } else {
                g.drawArc(EDGE, my, size, size, 0, 360);
                if (e.chosen) {
                    g.fillArc(EDGE + 2, my + 2, size - 3, size - 3, 0, 360);
                }
            }
        }
        if (e.image != null) {
            g.drawImage(e.image, EDGE + mark, y + high / 2, Graphics.VCENTER | Graphics.LEFT);
        }
        int x = left(e);
        int room = width - x - EDGE;
        g.setColor(ink);
        g.setFont(f);
        if (policy == TEXT_WRAP_OFF) {
            g.drawString(Look.cut(f, e.text, room), x, y + (high - f.getHeight()) / 2, 0);
        } else {
            int tall = Look.wrapped(null, f, e.text, 0, 0, room, 0);
            Look.wrapped(g, f, e.text, x, y + (high - tall) / 2, room, Graphics.LEFT);
        }
    }
}
