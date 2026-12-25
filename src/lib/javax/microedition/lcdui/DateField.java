/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;
import java.util.Calendar;
import java.util.Date;
import java.util.TimeZone;

public class DateField extends Item {
    public static final int DATE = 1;
    public static final int TIME = 2;
    public static final int DATE_TIME = 3;

    private static final int[] PARTS = { Calendar.YEAR, Calendar.MONTH, Calendar.DAY_OF_MONTH, Calendar.HOUR_OF_DAY, Calendar.MINUTE };
    private static final long[] STEPS = { 0, 0, 86400000L, 3600000L, 60000L };

    private int mode;
    private final TimeZone zone;
    private Date date;
    private int part = -1;      // the one being changed, -1 when none is

    public DateField(String label, int mode) {
        this(label, mode, null);
    }

    public DateField(String label, int mode, TimeZone zone) {
        super(label);
        this.zone = zone == null ? TimeZone.getDefault() : zone;
        setInputMode(mode);
    }

    public Date getDate() {
        return date == null ? null : new Date(date.getTime());
    }

    public void setDate(Date date) {
        this.date = date == null ? null : new Date(date.getTime());
        update();
    }

    public int getInputMode() {
        return mode;
    }

    public void setInputMode(int mode) {
        if (mode < DATE || mode > DATE_TIME) {
            throw new IllegalArgumentException();
        }
        this.mode = mode;
        update();
    }

    boolean focusable() {
        return true;
    }

    int contentWidth(int most) {
        return most;
    }

    int contentHeight(int width) {
        return Look.TEXT.getHeight() + 4;
    }

    void focusOut() {
        part = -1;
    }

    private Calendar calendar() {
        Calendar c = Calendar.getInstance(zone);
        c.setTime(date);
        return c;
    }

    private void step(int by) {
        if (part >= 2) {
            date = new Date(date.getTime() + by * STEPS[part]);
        } else {
            Calendar c = calendar();
            int year = c.get(Calendar.YEAR);
            int month = c.get(Calendar.MONTH) + (part == 1 ? by : 0);
            year += part == 0 ? by : month < 0 ? -1 : month > 11 ? 1 : 0;
            int day = c.get(Calendar.DAY_OF_MONTH);
            c.set(Calendar.DAY_OF_MONTH, day > 28 ? 28 : day);
            c.set(Calendar.YEAR, year);
            c.set(Calendar.MONTH, (month + 12) % 12);
            date = c.getTime();
        }
        altered();
    }

    boolean keyIn(int key, boolean repeated) {
        int first = mode == TIME ? 3 : 0;
        int last = mode == DATE ? 2 : 4;
        if (key == Phone.FIRE) {
            if (date == null) {
                date = new Date(mode == TIME ? 0 : System.currentTimeMillis());
                altered();
            }
            part = part < 0 ? first : -1;
            update();
            return true;
        }
        if (part < 0) {
            return false;
        }
        if (key == Phone.LEFT || key == Phone.RIGHT) {
            part += key == Phone.LEFT ? -1 : 1;
            part = part < first ? last : part > last ? first : part;
            update();
            return true;
        }
        if (key == Phone.UP || key == Phone.DOWN) {
            step(key == Phone.UP ? 1 : -1);
            return true;
        }
        return false;
    }

    void tappedAt(int x, int y) {
        keyIn(Phone.FIRE, false);
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        g.setColor(focused ? Look.CHOSEN : Look.EDGE);
        g.drawRect(0, 0, width - 1, height - 1);
        g.setFont(Look.TEXT);
        g.setColor(Look.INK);
        if (date == null) {
            g.drawString("- - -", 3, 2, 0);
            return;
        }
        Calendar c = calendar();
        int x = 3;
        for (int i = mode == TIME ? 3 : 0; i <= (mode == DATE ? 2 : 4); i++) {
            int value = c.get(PARTS[i]) + (i == 1 ? 1 : 0);
            String s = (value < 10 ? "0" : "") + value;
            int wide = Look.TEXT.stringWidth(s);
            if (i == part) {
                g.setColor(Look.CHOSEN);
                g.fillRect(x, 2, wide, height - 4);
            }
            g.setColor(i == part ? Look.CHOSEN_INK : Look.INK);
            g.drawString(s, x, 2, 0);
            x += wide;
            if (i < (mode == DATE ? 2 : 4)) {
                String between = i < 2 ? "-" : i == 2 ? "  " : ":";
                g.setColor(Look.INK);
                g.drawString(between, x, 2, 0);
                x += Look.TEXT.stringWidth(between);
            }
        }
    }
}
