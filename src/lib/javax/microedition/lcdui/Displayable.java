/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;
import java.util.Vector;

public abstract class Displayable {
    private String title;
    private Ticker ticker;
    final Vector commands = new Vector();
    CommandListener listener;
    private int lastWidth = -1;
    private boolean settling;
    private int lastHeight = -1;

    // The menu of commands, when it's open
    private Vector menu;
    private int chosen;
    private int menuTop;

    Displayable() {
    }

    // --- The room its content has, from the screen's corner

    boolean whole() {     // the screen's all its own
        return false;
    }

    int top() {
        return whole() ? 0 : (title != null ? Look.BAR_HEIGHT : 0) + (ticker != null ? Look.SOFT_HEIGHT : 0);
    }

    int bottom() {
        return Display.PHONE.height - (whole() || softEmpty() ? 0 : Look.SOFT_HEIGHT);
    }

    boolean softEmpty() {
        return commands.isEmpty();
    }

    public int getWidth() {
        return Display.PHONE.width;
    }

    public int getHeight() {
        return bottom() - top();
    }

    // The same, for what the phone does itself: a game can answer the two above with a size of its own
    final int wide() {
        return Display.PHONE.width;
    }

    final int high() {
        return bottom() - top();
    }

    protected void sizeChanged(int w, int h) {
    }

    // Tells it its size when that isn't what it was last told
    // (A game that takes its commands away and adds them again when told of a size changes the size by that. It's told
    // once at a time, and of where it ended up)
    void settle() {
        int w = wide();
        int h = high();
        if (w != lastWidth || h != lastHeight) {
            if (settling) {
                return;
            }
            settling = true;
            try {
                resized(w, h);
                w = wide();
                h = high();
                if (w != lastWidth || h != lastHeight) {
                    resized(w, h);
                }
            } finally {
                settling = false;
            }
        }
    }

    private void resized(int w, int h) {
        lastWidth = w;
        lastHeight = h;
        sizeChanged(w, h);
    }

    void changed() {
        if (Display.PHONE.isShown(this)) {
            settle();
            Display.PHONE.repaint(this, 0, 0, Display.PHONE.width, Display.PHONE.height);
        }
    }

    public String getTitle() {
        return title;
    }

    public void setTitle(String title) {
        this.title = title;
        changed();
    }

    public Ticker getTicker() {
        return ticker;
    }

    public void setTicker(Ticker ticker) {
        this.ticker = ticker;
        changed();
    }

    public boolean isShown() {
        return Display.PHONE.isShown(this);
    }

    public void addCommand(Command c) {
        if (c == null) {
            throw new NullPointerException();
        }
        synchronized (commands) {
            if (commands.contains(c)) {
                return;
            }
            // By priority, the ones added first before
            int at = 0;
            while (at < commands.size() && ((Command) commands.elementAt(at)).getPriority() <= c.getPriority()) {
                at++;
            }
            commands.insertElementAt(c, at);
        }
        changed();
    }

    public void removeCommand(Command c) {
        if (c != null && commands.removeElement(c)) {
            changed();
        }
    }

    public void setCommandListener(CommandListener l) {
        listener = l;
    }

    void act(Command c) {
        CommandListener l = listener;
        if (l != null) {
            l.commandAction(c, this);
        }
    }

    // --- Soft keys: going back on the right, the rest on the left, in a menu when there's more than one

    // (Another thread can add or remove one at any time)
    static void copy(Vector from, Vector to) {
        synchronized (from) {
            for (int i = 0; i < from.size(); i++) {
                to.addElement(from.elementAt(i));
            }
        }
    }

    // The commands there are now, a focused item's too
    Vector present() {
        Vector all = new Vector();
        copy(commands, all);
        return all;
    }

    private static boolean goesBack(Command c) {
        int type = c.getCommandType();
        return type == Command.BACK || type == Command.CANCEL || type == Command.EXIT || type == Command.STOP;
    }

    private Command right() {
        Vector all = present();
        Command back = null;
        for (int i = 0; i < all.size() && back == null; i++) {
            Command c = (Command) all.elementAt(i);
            back = goesBack(c) ? c : null;
        }
        return back != null ? back : all.size() == 2 ? (Command) all.elementAt(1) : null;
    }

    private Vector left() {
        Vector all = present();
        Command right = right();
        Vector left = new Vector();
        for (int i = 0; i < all.size(); i++) {
            if (all.elementAt(i) != right) {
                left.addElement(all.elementAt(i));
            }
        }
        return left;
    }

    boolean menuOpen() {
        return menu != null;
    }

    private void menuKey(int key) {
        int n = menu.size();
        if (key == Phone.UP || key == Phone.DOWN) {
            chosen = (chosen + (key == Phone.UP ? n - 1 : 1)) % n;
        } else if (key == Phone.FIRE || key == Phone.SOFT_LEFT) {
            choose(chosen);
        } else if (key < 10 && key > 0 && key <= n) {
            choose(key - 1);
        } else if (key == Phone.SOFT_RIGHT || key == Phone.CLEAR) {
            menu = null;
        }
        changed();
    }

    private void choose(int n) {
        Command c = (Command) menu.elementAt(n);
        menu = null;
        changed();
        command(c);
    }

    // One of its own commands, or a focused item's
    void command(Command c) {
        act(c);
    }

    // True when a key was the commands'. (A canvas that has the whole screen shows none: some games draw them there
    // themselves, tell no one to listen for them, and wait for the key)
    private boolean softKey(int key) {
        if (present().isEmpty() || (key != Phone.SOFT_LEFT && key != Phone.SOFT_RIGHT) || (listener == null && whole())) {
            return false;
        }
        if (key == Phone.SOFT_RIGHT) {
            Command c = right();
            if (c != null) {
                command(c);
            }
            return true;
        }
        Vector left = left();
        if (left.size() == 1) {
            command((Command) left.elementAt(0));
        } else if (left.size() > 1) {
            menu = left;
            chosen = 0;
            changed();
        }
        return true;
    }

    private int softSwallowed;   // keys whose press was the commands', so their release is too

    final void key(int type, int key) {
        if (type == Phone.RELEASE) {
            if ((softSwallowed >> key & 1) != 0) {
                softSwallowed &= ~(1 << key);
                return;
            }
            keyUp(key);
            return;
        }
        if (menu != null) {
            softSwallowed |= 1 << key;
            if (type == Phone.PRESS || key == Phone.UP || key == Phone.DOWN) {
                menuKey(key);
            }
            return;
        }
        if ((softSwallowed >> key & 1) != 0) {
            return;
        }
        if (type == Phone.PRESS && softKey(key)) {
            softSwallowed |= 1 << key;
            return;
        }
        keyDown(key, type == Phone.REPEAT);
    }

    void keyDown(int key, boolean repeated) {
    }

    void keyUp(int key) {
    }

    boolean types() {
        return false;
    }

    void typed(char c) {
    }

    final void pointer(int type, int x, int y) {
        Display phone = Display.PHONE;
        int rowHigh = Look.TEXT.getHeight() + Look.GAP;
        if (menu != null) {
            if (type == Phone.TOUCH) {
                int row = (y - menuTop) / rowHigh;
                if (y >= menuTop && row < menu.size()) {
                    choose(row);
                } else {
                    menu = null;
                    changed();
                }
            }
            return;
        }
        if (type == Phone.TOUCH && !whole() && !present().isEmpty() && y >= bottom()) {
            softKey(x < phone.width / 2 ? Phone.SOFT_LEFT : Phone.SOFT_RIGHT);
            return;
        }
        touched(type, x, y - top());
    }

    void touched(int type, int x, int y) {
    }

    // --- Shown and hidden

    void appear() {
    }

    void hidden() {
        menu = null;
        softSwallowed = 0;
    }

    // How long the events thread may sleep, 0 for ever
    long idle() {
        if (ticker != null && !whole()) {
            ticker.move();
            Display.PHONE.repaint(this, 0, 0, Display.PHONE.width, top());
            return 100;
        }
        return 0;
    }

    // --- Painting

    abstract void paintContent(Graphics g);

    final void paintAll(Graphics g) {
        Display phone = Display.PHONE;
        int x = g.getClipX();
        int y = g.getClipY();
        int w = g.getClipWidth();
        int h = g.getClipHeight();
        int from = y > top() ? y : top();
        int to = y + h < bottom() ? y + h : bottom();
        if (from < to) {
            Graphics content = g.part(x, from, w, to - from, 0, top());
            paintContent(content);
        }
        g.start(x, y, w, h);
        if (!whole()) {
            int at = 0;
            if (title != null) {
                g.setColor(Look.BAR);
                g.fillRect(0, 0, phone.width, Look.BAR_HEIGHT);
                g.setColor(Look.BAR_INK);
                g.setFont(Look.BOLD);
                g.drawString(Look.cut(Look.BOLD, title, phone.width - 2 * Look.GAP), Look.GAP, 1, 0);
                at = Look.BAR_HEIGHT;
            }
            if (ticker != null) {
                g.setColor(Look.EDGE);
                g.fillRect(0, at, phone.width, Look.SOFT_HEIGHT);
                g.setColor(Look.INK);
                g.setFont(Look.SMALL);
                ticker.paint(g, at + 1, phone.width);
            }
            if (!softEmpty()) {
                paintSoft(g);
            }
        }
        if (menu != null) {
            paintMenu(g);
        }
    }

    private void paintSoft(Graphics g) {
        Display phone = Display.PHONE;
        int y = phone.height - Look.SOFT_HEIGHT;
        Vector left = left();
        Command right = right();
        int room = phone.width / 2 - 2 * Look.GAP;
        g.setColor(Look.BAR);
        g.fillRect(0, y, phone.width, Look.SOFT_HEIGHT);
        g.setColor(Look.BAR_INK);
        g.setFont(Look.SMALL);
        if (menu != null) {
            g.drawString("Select", Look.GAP, y + 1, 0);
            g.drawString("Back", phone.width - Look.GAP, y + 1, Graphics.TOP | Graphics.RIGHT);
            return;
        }
        if (left.size() > 0) {
            String text = left.size() > 1 ? "Options" : ((Command) left.elementAt(0)).getLabel();
            g.drawString(Look.cut(Look.SMALL, text, room), Look.GAP, y + 1, 0);
        }
        if (right != null) {
            g.drawString(Look.cut(Look.SMALL, right.getLabel(), room), phone.width - Look.GAP, y + 1, Graphics.TOP | Graphics.RIGHT);
        }
    }

    private void paintMenu(Graphics g) {
        Display phone = Display.PHONE;
        int row = Look.TEXT.getHeight() + Look.GAP;
        int high = menu.size() * row;
        if (whole()) {
            paintSoft(g);
        }
        int end = phone.height - Look.SOFT_HEIGHT;
        // (More than fit: from the one that has the chosen one last)
        int fit = end / row;
        int first = menu.size() > fit && chosen >= fit ? chosen - fit + 1 : 0;
        int y = end - (high < end ? high : fit * row);
        menuTop = y - first * row;
        g.setFont(Look.TEXT);
        g.setColor(Look.EDGE);
        g.drawLine(0, y - 1, phone.width, y - 1);
        for (int i = first; i < menu.size() && y + row <= end; i++, y += row) {
            g.setColor(i == chosen ? Look.CHOSEN : Look.PAPER);
            g.fillRect(0, y, phone.width, row);
            g.setColor(i == chosen ? Look.CHOSEN_INK : Look.INK);
            g.drawString(Look.cut(Look.TEXT, ((Command) menu.elementAt(i)).getLongest(), phone.width - 2 * Look.GAP), Look.GAP, y + Look.GAP / 2, 0);
        }
    }
}
