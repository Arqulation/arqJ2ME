/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public abstract class TimeZone {
    private static TimeZone usual;

    public TimeZone() {
    }

    public abstract int getOffset(int era, int year, int month, int day, int dayOfWeek, int ms);

    public abstract int getRawOffset();

    public abstract boolean useDaylightTime();

    public String getID() {
        return null;
    }

    // "GMT", or hours and minutes from it: GMT+2, GMT-03:30
    public static synchronized TimeZone getTimeZone(String id) {
        int offset = 0;
        String name = "GMT";
        if (id == null) {
            throw new NullPointerException();
        }
        if (id.startsWith("GMT") && id.length() > 4 && (id.charAt(3) == '+' || id.charAt(3) == '-')) {
            int hours = 0;
            int minutes = 0;
            String rest = id.substring(4);
            int colon = rest.indexOf(':');
            try {
                if (colon >= 0) {
                    hours = Integer.parseInt(rest.substring(0, colon));
                    minutes = Integer.parseInt(rest.substring(colon + 1));
                } else {
                    hours = Integer.parseInt(rest);
                    if (rest.length() > 2) {
                        minutes = hours % 100;
                        hours /= 100;
                    }
                }
                if (hours >= 0 && hours < 24 && minutes >= 0 && minutes < 60) {
                    offset = (hours * 60 + minutes) * 60000;
                    offset = id.charAt(3) == '-' ? -offset : offset;
                    name = id;
                }
            } catch (NumberFormatException e) {
                // (GMT for one that can't be read)
            }
        }
        return new FixedZone(name, offset);
    }

    public static synchronized TimeZone getDefault() {
        if (usual == null) {
            usual = new FixedZone("GMT", 0);
        }
        return usual;
    }

    public static String[] getAvailableIDs() {
        return new String[] { "GMT" };
    }
}
