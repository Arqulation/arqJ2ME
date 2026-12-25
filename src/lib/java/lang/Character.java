/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public final class Character {
    public static final int MIN_RADIX = 2;
    public static final int MAX_RADIX = 36;
    public static final char MIN_VALUE = '\u0000';
    public static final char MAX_VALUE = '\uffff';

    private final char value;

    public Character(char value) {
        this.value = value;
    }

    public static native char toLowerCase(char c);

    public static native char toUpperCase(char c);

    public static boolean isLowerCase(char c) {
        return toUpperCase(c) != c || c == '\u00df';
    }

    public static boolean isUpperCase(char c) {
        return toLowerCase(c) != c;
    }

    public static boolean isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    public static int digit(char c, int radix) {
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : -1;
        return radix < MIN_RADIX || radix > MAX_RADIX || v >= radix ? -1 : v;
    }

    public char charValue() {
        return value;
    }

    public String toString() {
        return String.valueOf(value);
    }

    public int hashCode() {
        return value;
    }

    public boolean equals(Object other) {
        return other instanceof Character && ((Character) other).value == value;
    }
}
