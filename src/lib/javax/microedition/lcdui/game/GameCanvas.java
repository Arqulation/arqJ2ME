/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui.game;

import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.GameScreen;

public abstract class GameCanvas extends GameScreen {
    public static final int UP_PRESSED = 1 << UP;
    public static final int DOWN_PRESSED = 1 << DOWN;
    public static final int LEFT_PRESSED = 1 << LEFT;
    public static final int RIGHT_PRESSED = 1 << RIGHT;
    public static final int FIRE_PRESSED = 1 << FIRE;
    public static final int GAME_A_PRESSED = 1 << GAME_A;
    public static final int GAME_B_PRESSED = 1 << GAME_B;
    public static final int GAME_C_PRESSED = 1 << GAME_C;
    public static final int GAME_D_PRESSED = 1 << GAME_D;

    protected GameCanvas(boolean suppressKeyEvents) {
        super(suppressKeyEvents);
    }

    protected Graphics getGraphics() {
        return newGraphics();
    }

    public int getKeyStates() {
        return keyStates();
    }

    public void paint(Graphics g) {
        paintPicture(g);
    }

    public void flushGraphics(int x, int y, int width, int height) {
        flush(x, y, width, height);
    }

    public void flushGraphics() {
        flush(0, 0, Integer.MAX_VALUE, Integer.MAX_VALUE);   // (all there is)
    }
}
