/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public final class Integer {
    public static final int MIN_VALUE = 0x80000000;
    public static final int MAX_VALUE = 0x7fffffff;

    private final int value;

    public Integer(int value) {
        this.value = value;
    }

    static char digit(int v) {
        return (char) (v < 10 ? '0' + v : 'a' + v - 10);
    }

    public static String toString(int v, int radix) {
        if (radix < Character.MIN_RADIX || radix > Character.MAX_RADIX) {
            radix = 10;
        }
        char[] text = new char[33];
        int at = 33;
        boolean negative = v < 0;
        int rest = negative ? v : -v;   // (below 0 there's room for the smallest)
        do {
            text[--at] = digit(-(rest % radix));
            rest /= radix;
        } while (rest != 0);
        if (negative) {
            text[--at] = '-';
        }
        return new String(text, at, 33 - at);
    }

    private static String unsigned(int v, int bits) {
        char[] text = new char[32];
        int at = 32;
        do {
            text[--at] = digit(v & (1 << bits) - 1);
            v >>>= bits;
        } while (v != 0);
        return new String(text, at, 32 - at);
    }

    public static String toHexString(int v) {
        return unsigned(v, 4);
    }

    public static String toOctalString(int v) {
        return unsigned(v, 3);
    }

    public static String toBinaryString(int v) {
        return unsigned(v, 1);
    }

    public static String toString(int v) {
        return toString(v, 10);
    }

    public static int parseInt(String text) {
        return parseInt(text, 10);
    }

    public static int parseInt(String text, int radix) {
        if (text == null) {
            throw new NumberFormatException("null");
        }
        long v = Long.parse(text, radix, 0x80000000L);
        if (v != (int) v) {
            throw new NumberFormatException(text);
        }
        return (int) v;
    }

    public static Integer valueOf(String text) {
        return new Integer(parseInt(text, 10));
    }

    public static Integer valueOf(String text, int radix) {
        return new Integer(parseInt(text, radix));
    }

    public byte byteValue() {
        return (byte) value;
    }

    public short shortValue() {
        return (short) value;
    }

    public int intValue() {
        return value;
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
        return value;
    }

    public boolean equals(Object other) {
        return other instanceof Integer && ((Integer) other).value == value;
    }
}
