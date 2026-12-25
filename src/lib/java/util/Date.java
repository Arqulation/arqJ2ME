/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public class Date {
    private long time;

    public Date() {
        this(System.currentTimeMillis());
    }

    public Date(long time) {
        this.time = time;
    }

    public long getTime() {
        return time;
    }

    public void setTime(long time) {
        this.time = time;
    }

    public boolean equals(Object other) {
        return other instanceof Date && ((Date) other).time == time;
    }

    public int hashCode() {
        return (int) (time ^ time >>> 32);
    }

    public String toString() {
        Calendar c = Calendar.getInstance();
        c.setTime(this);
        return c.toString();
    }
}
