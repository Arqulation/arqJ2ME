/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;

public class Gauge extends Item {
    public static final int INDEFINITE = -1;
    public static final int CONTINUOUS_IDLE = 0;
    public static final int INCREMENTAL_IDLE = 1;
    public static final int CONTINUOUS_RUNNING = 2;
    public static final int INCREMENTAL_UPDATING = 3;

    private final boolean interactive;
    private int most;
    private int value;

    public Gauge(String label, boolean interactive, int maxValue, int initialValue) {
        super(label);
        this.interactive = interactive;
        if (maxValue <= 0 && (maxValue != INDEFINITE || interactive)) {
            throw new IllegalArgumentException();
        }
        most = maxValue;
        setValue(initialValue);
    }

    public void setValue(int value) {
        if (most == INDEFINITE) {
            if (value < CONTINUOUS_IDLE || value > INCREMENTAL_UPDATING) {
                throw new IllegalArgumentException();
            }
        } else {
            value = value < 0 ? 0 : value > most ? most : value;
        }
        this.value = value;
        update();
    }

    public int getValue() {
        return value;
    }

    public void setMaxValue(int maxValue) {
        if (maxValue <= 0 && (maxValue != INDEFINITE || interactive)) {
            throw new IllegalArgumentException();
        }
        boolean was = most == INDEFINITE;
        most = maxValue;
        if (was != (most == INDEFINITE)) {
            value = 0;
        } else if (most != INDEFINITE && value > most) {
            value = most;
        }
        update();
    }

    public int getMaxValue() {
        return most;
    }

    public boolean isInteractive() {
        return interactive;
    }

    boolean focusable() {
        return interactive || super.focusable();
    }

    int contentWidth(int most) {
        return most;
    }

    int contentHeight(int width) {
        return Look.TEXT.getHeight();
    }

    boolean keyIn(int key, boolean repeated) {
        if (!interactive || (key != Phone.LEFT && key != Phone.RIGHT)) {
            return false;
        }
        int was = value;
        setValue(value + (key == Phone.LEFT ? -1 : 1));
        if (value != was) {
            altered();
        }
        return true;
    }

    void tappedAt(int x, int y) {
        if (interactive && w > 0) {
            setValue((x * most + w / 2) / w);
            altered();
        }
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        g.setColor(focused ? Look.CHOSEN : Look.EDGE);
        g.drawRect(0, 1, width - 1, height - 3);
        g.setColor(Look.CHOSEN);
        if (most != INDEFINITE) {
            g.fillRect(2, 3, (int) ((long) (width - 4) * value / most), height - 6);
        } else if (value >= CONTINUOUS_RUNNING) {
            g.fillRect(width / 3, 3, width / 3, height - 6);
        }
    }
}
