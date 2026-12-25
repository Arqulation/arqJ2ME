/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public final class Long {
    public static final long MIN_VALUE = 0x8000000000000000L;
    public static final long MAX_VALUE = 0x7fffffffffffffffL;

    private final long value;

    public Long(long value) {
        this.value = value;
    }

    public static String toString(long v, int radix) {
        if (radix < Character.MIN_RADIX || radix > Character.MAX_RADIX) {
            radix = 10;
        }
        char[] text = new char[65];
        int at = 65;
        boolean negative = v < 0;
        long rest = negative ? v : -v;
        do {
            text[--at] = Integer.digit((int) -(rest % radix));
            rest /= radix;
        } while (rest != 0);
        if (negative) {
            text[--at] = '-';
        }
        return new String(text, at, 65 - at);
    }

    public static String toString(long v) {
        return toString(v, 10);
    }

    // (counted below 0, where there's room for the smallest; most is how far down it may go)
    static long parse(String text, int radix, long most) {
        int n = text.length();
        boolean negative = n > 0 && text.charAt(0) == '-';
        int at = negative ? 1 : 0;
        if (radix < Character.MIN_RADIX || radix > Character.MAX_RADIX || at >= n) {
            throw new NumberFormatException(text);
        }
        long least = most == MIN_VALUE ? MIN_VALUE : -most;
        long v = 0;
        for (; at < n; at++) {
            int digit = Character.digit(text.charAt(at), radix);
            if (digit < 0 || v < least / radix || v * radix < least + digit) {
                throw new NumberFormatException(text);
            }
            v = v * radix - digit;
        }
        if (!negative && v == least) {
            throw new NumberFormatException(text);
        }
        return negative ? v : -v;
    }

    public static long parseLong(String text) {
        return parseLong(text, 10);
    }

    public static long parseLong(String text, int radix) {
        if (text == null) {
            throw new NumberFormatException("null");
        }
        return parse(text, radix, MIN_VALUE);
    }

    public long longValue() {
        return value;
    }

    public float floatValue() {
        return value;
    }

    public double doubleValue() {
        return value;
    }

    public String toString() {
        return toString(value, 10);
    }

    public int hashCode() {
        return (int) (value ^ value >>> 32);
    }

    public boolean equals(Object other) {
        return other instanceof Long && ((Long) other).value == value;
    }
}
