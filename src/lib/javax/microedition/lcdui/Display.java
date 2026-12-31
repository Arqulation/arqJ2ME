/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Events;
import arq.Phone;
import arq.Sound;
import java.util.Vector;
import javax.microedition.midlet.MIDlet;

public class Display {
    public static final int LIST_ELEMENT = 1;
    public static final int CHOICE_GROUP_ELEMENT = 2;
    public static final int ALERT = 3;
    public static final int COLOR_BACKGROUND = 0;
    public static final int COLOR_FOREGROUND = 1;
    public static final int COLOR_HIGHLIGHTED_BACKGROUND = 2;
    public static final int COLOR_HIGHLIGHTED_FOREGROUND = 3;
    public static final int COLOR_BORDER = 4;
    public static final int COLOR_HIGHLIGHTED_BORDER = 5;

    static final Display PHONE = new Display();

    final int width = Phone.width();
    final int height = Phone.height();
    private final int[] picture = new int[width * height];   // what Canvas.paint draws on
    private final Object painting = new Object();            // held while something's painted
    // Phones had one picture for what's painted and what's flushed, and some games paint over what they flushed, or flush
    // while they paint. So what's flushed is put in the picture for painting too, when there's more to paint.
    private boolean inPaint;
    private boolean flushed;

    // Under this object's lock:
    private Displayable current;     // what setCurrent was last given
    private Displayable shown;       // what the events thread has put up
    private boolean dirty;
    private int left;
    private int top;
    private int right;
    private int bottom;
    private final Vector serial = new Vector();
    private int ready;               // how many of those may run: each waits for what was to be painted when it came, and
                                     // for nothing after that, as a game can ask for the next in the middle of every one
    private long held;               // until when a new screen waits for the game's startApp, 0 when it doesn't

    private int pressed;             // keys pressed since GameCanvas last asked

    private Display() {
        for (int i = 0; i < picture.length; i++) {
            picture[i] = 0xff000000;
        }
    }

    public static Display getDisplay(MIDlet midlet) {
        if (midlet == null) {
            throw new NullPointerException();
        }
        return PHONE;
    }

    public int getColor(int which) {
        switch (which) {
            case COLOR_BACKGROUND: return Look.PAPER;
            case COLOR_FOREGROUND: return Look.INK;
            case COLOR_HIGHLIGHTED_BACKGROUND: return Look.CHOSEN;
            case COLOR_HIGHLIGHTED_FOREGROUND: return Look.CHOSEN_INK;
            case COLOR_BORDER: return Look.EDGE;
            case COLOR_HIGHLIGHTED_BORDER: return Look.CHOSEN;
            default: throw new IllegalArgumentException();
        }
    }

    public int getBorderStyle(boolean highlighted) {
        return Graphics.SOLID;
    }

    public boolean isColor() {
        return true;
    }

    public int numColors() {
        return 65536;
    }

    public int numAlphaLevels() {
        return 256;
    }

    public synchronized Displayable getCurrent() {
        return current;
    }

    public void setCurrent(Displayable next) {
        if (next == null) {
            return;     // (to the background: there's nothing else to look at)
        }
        if (next instanceof Alert) {
            Displayable back = getCurrent();
            ((Alert) next).show(back instanceof Alert ? ((Alert) back).after : back);
        }
        put(next);
    }

    public void setCurrent(Alert alert, Displayable next) {
        if (alert == null || next == null) {
            throw new NullPointerException();
        }
        if (next instanceof Alert) {
            throw new IllegalArgumentException();
        }
        alert.show(next);
        put(alert);
    }

    public void setCurrentItem(Item item) {
        if (item.owner == null) {
            throw new IllegalStateException();
        }
        item.owner.focus(item);
        put(item.owner);
    }

    private synchronized void put(Displayable next) {
        current = next;
        Phone.unpark();
    }

    public void callSerially(Runnable r) {
        if (r == null) {
            throw new NullPointerException();
        }
        synchronized (this) {
            if (!dirty && ready == serial.size()) {
                ready++;
            }
            serial.addElement(r);
        }
        Phone.unpark();
    }

    public boolean flashBacklight(int ms) {
        if (ms < 0) {
            throw new IllegalArgumentException();
        }
        return true;
    }

    public boolean vibrate(int ms) {
        if (ms < 0) {
            throw new IllegalArgumentException();
        }
        Phone.vibrate(ms);
        return true;
    }

    public int getBestImageWidth(int type) {
        return bestSize(type);
    }

    public int getBestImageHeight(int type) {
        return bestSize(type);
    }

    private int bestSize(int type) {
        if (type < LIST_ELEMENT || type > ALERT) {
            throw new IllegalArgumentException();
        }
        return type == ALERT ? width / 3 : Look.TEXT.getHeight();
    }

    synchronized boolean isShown(Displayable d) {
        return shown == d && current == d;
    }

    // --- Painting

    // Part of what's shown, from the screen's corner
    void repaint(Displayable d, int x, int y, int w, int h) {
        int x1 = x + w;
        int y1 = y + h;
        x = x < 0 ? 0 : x;
        y = y < 0 ? 0 : y;
        x1 = x1 > width ? width : x1;
        y1 = y1 > height ? height : y1;
        synchronized (this) {
            if (d != shown || x >= x1 || y >= y1) {
                return;
            }
            if (!dirty) {
                left = x;
                top = y;
                right = x1;
                bottom = y1;
                dirty = true;
            } else {
                left = x < left ? x : left;
                top = y < top ? y : top;
                right = x1 > right ? x1 : right;
                bottom = y1 > bottom ? y1 : bottom;
            }
        }
        Phone.unpark();
    }

    void paintNow() {
        synchronized (painting) {
            Displayable d;
            int x;
            int y;
            int w;
            int h;
            synchronized (this) {
                if (!dirty || shown == null) {
                    return;
                }
                dirty = false;
                ready = serial.size();
                d = shown;
                x = left;
                y = top;
                w = right - left;
                h = bottom - top;
            }
            if (flushed) {
                flushed = false;
                Phone.keep(picture, 0, 0, width, height);
            }
            Graphics g = new Graphics(picture, width, height);
            g.setClip(x, y, w, h);
            g.limit();
            inPaint = true;
            try {
                d.paintAll(g);
            } catch (Throwable e) {
                e.printStackTrace();
            }
            inPaint = false;
            Phone.flush(picture, width, height, x, y, w, h, x, y);
        }
    }

    // A GameCanvas's own picture, when it's what is shown
    void flush(Displayable d, int[] pixels, int w, int h, int sx, int sy, int cw, int ch, int x, int y) {
        synchronized (painting) {
            if (isShown(d) && !d.menuOpen()) {
                Phone.flush(pixels, w, h, sx, sy, cw, ch, x, y);
                if (inPaint) {
                    Phone.keep(picture, x, y, cw < w - sx ? cw : w - sx, ch < h - sy ? ch : h - sy);
                } else {
                    flushed = true;
                }
            }
        }
    }

    // --- The events thread

    // Phones ran startApp to its end before they told a game that its screen is up, and there are games that count
    // on what it loads. One that never ends gets its screen all the same.
    private static final int MOST_HELD = 2000;

    synchronized void starting(boolean yes) {
        held = yes ? System.currentTimeMillis() + MOST_HELD : 0;
        Phone.unpark();
    }

    // For how many ms more, 0 for not
    private synchronized long holding() {
        long left = held == 0 ? 0 : held - System.currentTimeMillis();
        if (left <= 0) {
            held = 0;
            return 0;
        }
        return left;
    }

    private static void sizeUp(Displayable d) {
        d.settle();
    }

    private boolean change() {
        Displayable old;
        Displayable next;
        synchronized (this) {
            if (current == shown || holding() != 0) {
                return false;
            }
            old = shown;
            next = current;
            shown = next;
            dirty = false;
        }
        if (old != null) {
            old.hidden();
        }
        sizeUp(next);
        next.appear();
        repaint(next, 0, 0, width, height);
        return true;
    }

    private boolean event(int[] e) {
        int type = Phone.event(e);
        if (type == Phone.NONE) {
            return false;
        }
        if (type == Phone.SOUND) {
            Sound.ended(e[1], e[2] != 0);
            return true;
        }
        Displayable d;
        synchronized (this) {
            d = shown;
        }
        if (type == Phone.PRESS) {
            synchronized (this) {
                pressed |= 1 << e[1];
            }
        }
        if (d != null) {
            switch (type) {
                case Phone.PRESS:
                case Phone.RELEASE:
                case Phone.REPEAT:
                    d.key(type, e[1]);
                    break;
                case Phone.TYPED:
                    d.typed((char) e[1]);
                    break;
                default:
                    d.pointer(type, e[1], e[2]);
                    break;
            }
        }
        return true;
    }

    private boolean runNext() {
        Runnable r;
        synchronized (this) {
            if (ready == 0) {
                return false;
            }
            ready--;
            r = (Runnable) serial.elementAt(0);
            serial.removeElementAt(0);
        }
        r.run();
        return true;
    }

    void loop() {
        int[] e = new int[3];
        boolean typing = false;
        for (;;) {
            boolean busy = false;
            try {
                busy = change();
                busy |= event(e);
                busy |= Events.run();
                paintNow();
                busy |= runNext();
                Displayable now;
                synchronized (this) {
                    now = shown;
                }
                if (typing != (now != null && now.types())) {
                    typing = !typing;
                    Phone.typing(typing);
                }
            } catch (Throwable problem) {
                problem.printStackTrace();
                busy = true;
            }
            if (!busy) {
                Displayable d;
                synchronized (this) {
                    d = shown;
                }
                long idle = d == null ? 0 : d.idle();
                long wait = holding();
                Phone.park(wait != 0 && (idle == 0 || wait < idle) ? wait : idle);
            }
        }
    }

    synchronized int takeKeys() {
        int keys = pressed | Phone.keys();
        pressed = 0;
        return keys;
    }
}
