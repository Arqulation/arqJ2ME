/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public abstract class Calendar {
    public static final int YEAR = 1;
    public static final int MONTH = 2;
    public static final int DATE = 5;
    public static final int DAY_OF_MONTH = 5;
    public static final int DAY_OF_WEEK = 7;
    public static final int AM_PM = 9;
    public static final int HOUR = 10;
    public static final int HOUR_OF_DAY = 11;
    public static final int MINUTE = 12;
    public static final int SECOND = 13;
    public static final int MILLISECOND = 14;
    public static final int SUNDAY = 1;
    public static final int MONDAY = 2;
    public static final int TUESDAY = 3;
    public static final int WEDNESDAY = 4;
    public static final int THURSDAY = 5;
    public static final int FRIDAY = 6;
    public static final int SATURDAY = 7;
    public static final int JANUARY = 0;
    public static final int FEBRUARY = 1;
    public static final int MARCH = 2;
    public static final int APRIL = 3;
    public static final int MAY = 4;
    public static final int JUNE = 5;
    public static final int JULY = 6;
    public static final int AUGUST = 7;
    public static final int SEPTEMBER = 8;
    public static final int OCTOBER = 9;
    public static final int NOVEMBER = 10;
    public static final int DECEMBER = 11;
    public static final int AM = 0;
    public static final int PM = 1;

    private long time;
    private TimeZone zone;

    protected Calendar() {
        zone = TimeZone.getDefault();
        time = System.currentTimeMillis();
    }

    public static synchronized Calendar getInstance() {
        return new Gregorian();
    }

    public static synchronized Calendar getInstance(TimeZone zone) {
        Calendar c = new Gregorian();
        c.setTimeZone(zone);
        return c;
    }

    public final Date getTime() {
        return new Date(getTimeInMillis());
    }

    public final void setTime(Date date) {
        setTimeInMillis(date.getTime());
    }

    protected long getTimeInMillis() {
        return time;
    }

    protected void setTimeInMillis(long time) {
        this.time = time;
    }

    public void setTimeZone(TimeZone zone) {
        this.zone = zone;
    }

    public TimeZone getTimeZone() {
        return zone;
    }

    public int get(int field) {
        return field(field);
    }

    public void set(int field, int value) {
        change(field, value);
    }

    // For a game's own kind, which has its time and nothing else
    private Calendar plain() {
        Calendar c = new Gregorian();
        c.setTimeZone(getTimeZone());
        c.setTimeInMillis(getTimeInMillis());
        return c;
    }

    int field(int field) {
        return plain().field(field);
    }

    void change(int field, int value) {
        Calendar c = plain();
        c.change(field, value);
        setTimeInMillis(c.getTimeInMillis());
    }

    public boolean before(Object when) {
        return when instanceof Calendar && getTimeInMillis() < ((Calendar) when).getTimeInMillis();
    }

    public boolean after(Object when) {
        return when instanceof Calendar && getTimeInMillis() > ((Calendar) when).getTimeInMillis();
    }

    public boolean equals(Object other) {
        return other instanceof Calendar && ((Calendar) other).getTimeInMillis() == getTimeInMillis()
                && ((Calendar) other).zone.getRawOffset() == zone.getRawOffset();
    }

    public int hashCode() {
        long t = getTimeInMillis();
        return (int) (t ^ t >>> 32);
    }
}
