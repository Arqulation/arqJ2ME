/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

public abstract class Canvas extends Displayable {
    public static final int UP = 1;
    public static final int DOWN = 6;
    public static final int LEFT = 2;
    public static final int RIGHT = 5;
    public static final int FIRE = 8;
    public static final int GAME_A = 9;
    public static final int GAME_B = 10;
    public static final int GAME_C = 11;
    public static final int GAME_D = 12;
    public static final int KEY_NUM0 = 48;
    public static final int KEY_NUM1 = 49;
    public static final int KEY_NUM2 = 50;
    public static final int KEY_NUM3 = 51;
    public static final int KEY_NUM4 = 52;
    public static final int KEY_NUM5 = 53;
    public static final int KEY_NUM6 = 54;
    public static final int KEY_NUM7 = 55;
    public static final int KEY_NUM8 = 56;
    public static final int KEY_NUM9 = 57;
    public static final int KEY_STAR = 42;
    public static final int KEY_POUND = 35;

    private boolean full;
    private boolean barred;    // the game asked for less than the full screen, and there are some that wait to see the difference
    private boolean asked;     // for its height, before it was the full screen
    private boolean awaited;   // the game may be waiting for its height to change: from where it asks, and since when
    private int asker;
    private long since;
    private boolean told;      // showNotify was called, and hideNotify not since

    protected Canvas() {
    }

    boolean whole() {
        return full;
    }

    boolean softEmpty() {
        return !barred && super.softEmpty();
    }

    public void setFullScreenMode(boolean mode) {
        if (full != mode || barred == mode) {
            awaited = mode && asked && !barred;
            full = mode;
            barred = !mode;
            changed();
        }
    }

    // A canvas has the whole screen from the start here, where a phone's grows a moment after setFullScreenMode. Some
    // games do nothing until they see that: one that has asked from the same place for a second, with nothing on the
    // screen yet, is told once what it was before.
    public int getHeight() {
        int high = super.getHeight();
        asked = true;
        if (awaited) {
            int from = Phone.caller();
            long now = System.currentTimeMillis();
            if (from != asker) {
                asker = from;
                since = now;
            } else if (now - since >= 1000) {
                awaited = false;
                return Phone.blank() ? high - Look.SOFT_HEIGHT : high;
            }
        }
        return high;
    }

    public boolean isDoubleBuffered() {
        return true;
    }

    // Phones with a touch screen had tall ones. On any other, some games ignore the keys when told there is one
    public boolean hasPointerEvents() {
        return Math.max(Display.PHONE.width, Display.PHONE.height) >= 400;
    }

    public boolean hasPointerMotionEvents() {
        return hasPointerEvents();
    }

    public boolean hasRepeatEvents() {
        return true;
    }

    private static final int[] GAMES = { FIRE, GAME_A, UP, GAME_B, LEFT, FIRE, RIGHT, GAME_C, DOWN, GAME_D };

    public int getGameAction(int code) {
        return action(code);
    }

    // The same whatever a game has put in its place
    static int action(int code) {
        int key = Phone.key(code);
        switch (key) {
            case Phone.UP: return UP;
            case Phone.DOWN: return DOWN;
            case Phone.LEFT: return LEFT;
            case Phone.RIGHT: return RIGHT;
            case Phone.FIRE: return FIRE;
            default: return key > 0 && key < 10 ? GAMES[key] : 0;
        }
    }

    public int getKeyCode(int action) {
        switch (action) {
            case UP: return Phone.code(Phone.UP);
            case DOWN: return Phone.code(Phone.DOWN);
            case LEFT: return Phone.code(Phone.LEFT);
            case RIGHT: return Phone.code(Phone.RIGHT);
            case FIRE: return Phone.code(Phone.FIRE);
            case GAME_A: return KEY_NUM1;
            case GAME_B: return KEY_NUM3;
            case GAME_C: return KEY_NUM7;
            case GAME_D: return KEY_NUM9;
            default: throw new IllegalArgumentException();
        }
    }

    private static final String[] NAMES = { "Up", "Down", "Left", "Right", "Select", "Soft1", "Soft2", "Clear" };

    public String getKeyName(int code) {
        int key = Phone.key(code);
        if (key >= Phone.UP) {
            return NAMES[key - Phone.UP];
        }
        return key >= 0 || code > 32 ? String.valueOf((char) code) : "Key " + code;
    }

    protected void keyPressed(int code) {
    }

    protected void keyRepeated(int code) {
    }

    protected void keyReleased(int code) {
    }

    protected void pointerPressed(int x, int y) {
    }

    protected void pointerReleased(int x, int y) {
    }

    protected void pointerDragged(int x, int y) {
    }

    protected void showNotify() {
    }

    protected void hideNotify() {
    }

    protected abstract void paint(Graphics g);

    public final void repaint(int x, int y, int w, int h) {
        // (Cut to the content here, so the sum can't pass an int's end)
        int right = x > 0 && w > Integer.MAX_VALUE - x ? Integer.MAX_VALUE : x + w;
        int bottom = y > 0 && h > Integer.MAX_VALUE - y ? Integer.MAX_VALUE : y + h;
        x = x < 0 ? 0 : x;
        y = y < 0 ? 0 : y;
        right = right > wide() ? wide() : right;
        bottom = bottom > high() ? high() : bottom;
        Display.PHONE.repaint(this, x, y + top(), right - x, bottom - y);
    }

    public final void repaint() {
        repaint(0, 0, wide(), high());
    }

    public final void serviceRepaints() {
        if (Display.PHONE.isShown(this)) {
            Display.PHONE.paintNow();
        }
    }

    boolean keysWanted(int key) {
        return true;
    }

    void keyDown(int key, boolean repeated) {
        if (!keysWanted(key)) {
            return;
        }
        if (repeated) {
            keyRepeated(Phone.code(key));
        } else {
            keyPressed(Phone.code(key));
        }
    }

    void keyUp(int key) {
        if (keysWanted(key)) {
            keyReleased(Phone.code(key));
        }
    }

    void touched(int type, int x, int y) {
        if (type == Phone.TOUCH) {
            pointerPressed(x, y);
        } else if (type == Phone.DRAG) {
            pointerDragged(x, y);
        } else {
            pointerReleased(x, y);
        }
    }

    void appear() {
        told = true;
        showNotify();
    }

    void hidden() {
        super.hidden();
        if (told) {
            told = false;
            hideNotify();
        }
    }

    void paintContent(Graphics g) {
        paint(g);
    }
}
