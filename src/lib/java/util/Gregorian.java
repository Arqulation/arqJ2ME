/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

// Days are counted from March 1st of the year 0, so a leap day is a year's last
final class Gregorian extends Calendar {
    private static final long DAY = 86400000L;
    private static final int TO_1970 = 719468;
    private static final String NAMES = "SunMonTueWedThuFriSatJanFebMarAprMayJunJulAugSepOctNovDec";

    private static long floor(long a, long b) {
        return a >= 0 ? a / b : -((b - 1 - a) / b);
    }

    private long local() {
        return getTimeInMillis() + getTimeZone().getRawOffset();
    }

    // The year, month (from 0) and day (from 1) a day is
    private static int[] date(long day) {
        long z = day + TO_1970;
        long era = floor(z, 146097);
        int ofEra = (int) (z - era * 146097);
        int yearOfEra = (ofEra - ofEra / 1460 + ofEra / 36524 - ofEra / 146096) / 365;
        int ofYear = ofEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
        int m = (5 * ofYear + 2) / 153;     // (from March)
        int month = m < 10 ? m + 2 : m - 10;
        return new int[] { (int) (era * 400) + yearOfEra + (month < 2 ? 1 : 0), month, ofYear - (153 * m + 2) / 5 + 1 };
    }

    private static long day(long year, long month, long date) {
        year += floor(month, 12);
        month -= floor(month, 12) * 12;
        long y = month < 2 ? year - 1 : year;
        long era = floor(y, 400);
        long yearOfEra = y - era * 400;
        long m = month < 2 ? month + 10 : month - 2;
        return era * 146097 + yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + (153 * m + 2) / 5 + date - 1 - TO_1970;
    }

    int field(int field) {
        long t = local();
        long day = floor(t, DAY);
        int ms = (int) (t - day * DAY);
        switch (field) {
            case YEAR:
                return date(day)[0];
            case MONTH:
                return date(day)[1];
            case DATE:
                return date(day)[2];
            case DAY_OF_WEEK:
                return (int) (day + 4 - floor(day + 4, 7) * 7) + 1;
            case AM_PM:
                return ms / 43200000;
            case HOUR:
                return ms / 3600000 % 12;
            case HOUR_OF_DAY:
                return ms / 3600000;
            case MINUTE:
                return ms / 60000 % 60;
            case SECOND:
                return ms / 1000 % 60;
            case MILLISECOND:
                return ms % 1000;
            default:
                throw new ArrayIndexOutOfBoundsException(field);
        }
    }

    void change(int field, int value) {
        long t = local();
        long day = floor(t, DAY);
        long ms = t - day * DAY;
        int[] date = date(day);
        switch (field) {
            case YEAR:
                day = day(value, date[1], date[2]);
                break;
            case MONTH:
                day = day(date[0], value, date[2]);
                break;
            case DATE:
                day += value - date[2];
                break;
            case DAY_OF_WEEK:
                day += value - field(DAY_OF_WEEK);
                break;
            default:
                int unit = field == AM_PM ? 43200000 : field == HOUR || field == HOUR_OF_DAY ? 3600000
                        : field == MINUTE ? 60000 : field == SECOND ? 1000 : 1;
                ms += (long) (value - field(field)) * unit;
        }
        setTimeInMillis(day * DAY + ms - getTimeZone().getRawOffset());
    }

    private static String two(int v) {
        return v < 10 ? "0" + v : String.valueOf(v);
    }

    public String toString() {
        int week = (field(DAY_OF_WEEK) - 1) * 3;
        int month = field(MONTH) * 3 + 21;
        return NAMES.substring(week, week + 3) + " " + NAMES.substring(month, month + 3) + " " + two(field(DATE)) + " "
                + two(field(HOUR_OF_DAY)) + ":" + two(field(MINUTE)) + ":" + two(field(SECOND)) + " " + getTimeZone().getID() + " "
                + field(YEAR);
    }
}
