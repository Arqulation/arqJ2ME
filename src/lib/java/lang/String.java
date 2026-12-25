/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

import arq.Encoding;
import java.io.UnsupportedEncodingException;

public final class String {
    private final char[] value;
    private final int offset;
    private final int count;

    public String() {
        value = new char[0];
        offset = count = 0;
    }

    public String(String other) {
        value = other.value;
        offset = other.offset;
        count = other.count;
    }

    public String(char[] chars) {
        this(chars, 0, chars.length);
    }

    public String(char[] chars, int from, int count) {
        if (from < 0 || count < 0 || from > chars.length - count) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : count < 0 ? count : from + count);
        }
        value = new char[count];
        System.arraycopy(chars, from, value, 0, count);
        offset = 0;
        this.count = count;
    }

    // The characters themselves, not a copy
    String(int from, int count, char[] chars) {
        value = chars;
        offset = from;
        this.count = count;
    }

    private static char[] decode(byte[] bytes, int from, int count, String encoding) throws UnsupportedEncodingException {
        if (from < 0 || count < 0 || from > bytes.length - count) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : count < 0 ? count : from + count);
        }
        return Encoding.decode(bytes, from, count, encoding == null ? Encoding.LATIN : Encoding.find(encoding));
    }

    public String(byte[] bytes, int from, int count, String encoding) throws UnsupportedEncodingException {
        if (encoding == null) {
            throw new NullPointerException();
        }
        value = decode(bytes, from, count, encoding);
        offset = 0;
        this.count = value.length;
    }

    public String(byte[] bytes, String encoding) throws UnsupportedEncodingException {
        this(bytes, 0, bytes.length, encoding);
    }

    public String(byte[] bytes, int from, int count) {
        if (from < 0 || count < 0 || from > bytes.length - count) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : count < 0 ? count : from + count);
        }
        value = Encoding.decode(bytes, from, count, Encoding.LATIN);
        offset = 0;
        this.count = value.length;
    }

    public String(byte[] bytes) {
        this(bytes, 0, bytes.length);
    }

    public String(StringBuffer buffer) {
        this(buffer.toString());
    }

    public int length() {
        return count;
    }

    public native char charAt(int index);

    public native int hashCode();

    public native boolean equals(Object other);

    public native int compareTo(String other);

    public native int indexOf(int c, int from);

    public native int indexOf(String text, int from);

    public native String intern();

    public int indexOf(int c) {
        return indexOf(c, 0);
    }

    public int indexOf(String text) {
        return indexOf(text, 0);
    }

    public int lastIndexOf(int c) {
        return lastIndexOf(c, count - 1);
    }

    public int lastIndexOf(int c, int from) {
        for (int i = from >= count ? count - 1 : from; i >= 0; i--) {
            if (value[offset + i] == c) {
                return i;
            }
        }
        return -1;
    }

    public void getChars(int from, int to, char[] into, int at) {
        if (from < 0 || to > count || from > to) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : to > count ? to : to - from);
        }
        System.arraycopy(value, offset + from, into, at, to - from);
    }

    public char[] toCharArray() {
        char[] chars = new char[count];
        System.arraycopy(value, offset, chars, 0, count);
        return chars;
    }

    public byte[] getBytes() {
        return Encoding.encode(value, offset, count, Encoding.LATIN);
    }

    public byte[] getBytes(String encoding) throws UnsupportedEncodingException {
        return Encoding.encode(value, offset, count, Encoding.find(encoding));
    }

    public boolean equalsIgnoreCase(String other) {
        return other != null && other.count == count && regionMatches(true, 0, other, 0, count);
    }

    public boolean regionMatches(boolean ignoreCase, int at, String other, int otherAt, int length) {
        if (at < 0 || otherAt < 0 || (long) at > (long) count - length || (long) otherAt > (long) other.count - length) {
            return false;
        }
        for (int i = 0; i < length; i++) {
            char a = value[offset + at + i];
            char b = other.value[other.offset + otherAt + i];
            if (a != b && (!ignoreCase || Character.toUpperCase(a) != Character.toUpperCase(b)
                    && Character.toLowerCase(a) != Character.toLowerCase(b))) {
                return false;
            }
        }
        return true;
    }

    public boolean startsWith(String text, int from) {
        return regionMatches(false, from, text, 0, text.count);
    }

    public boolean startsWith(String text) {
        return regionMatches(false, 0, text, 0, text.count);
    }

    public boolean endsWith(String text) {
        return regionMatches(false, count - text.count, text, 0, text.count);
    }

    public String substring(int from) {
        return substring(from, count);
    }

    public String substring(int from, int to) {
        if (from < 0 || to > count || from > to) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : to > count ? to : to - from);
        }
        return from == 0 && to == count ? this : new String(offset + from, to - from, value);
    }

    public String concat(String text) {
        if (text.count == 0) {
            return this;
        }
        char[] both = new char[count + text.count];
        getChars(0, count, both, 0);
        text.getChars(0, text.count, both, count);
        return new String(0, both.length, both);
    }

    public String replace(char from, char to) {
        int at = from == to ? -1 : indexOf(from);
        if (at < 0) {
            return this;
        }
        char[] chars = toCharArray();
        for (; at < count; at++) {
            if (chars[at] == from) {
                chars[at] = to;
            }
        }
        return new String(0, count, chars);
    }

    public String toLowerCase() {
        char[] chars = toCharArray();
        boolean changed = false;
        for (int i = 0; i < count; i++) {
            char c = chars[i];
            chars[i] = Character.toLowerCase(c);
            changed |= chars[i] != c;
        }
        return changed ? new String(0, count, chars) : this;
    }

    public String toUpperCase() {
        char[] chars = toCharArray();
        boolean changed = false;
        for (int i = 0; i < count; i++) {
            char c = chars[i];
            chars[i] = Character.toUpperCase(c);
            changed |= chars[i] != c;
        }
        return changed ? new String(0, count, chars) : this;
    }

    public String trim() {
        int from = 0;
        int to = count;
        while (from < to && value[offset + from] <= ' ') {
            from++;
        }
        while (to > from && value[offset + to - 1] <= ' ') {
            to--;
        }
        return substring(from, to);
    }

    public String toString() {
        return this;
    }

    public static String valueOf(Object o) {
        return o == null ? "null" : o.toString();
    }

    public static String valueOf(char[] chars) {
        return new String(chars);
    }

    public static String valueOf(char[] chars, int from, int count) {
        return new String(chars, from, count);
    }

    public static String valueOf(boolean v) {
        return v ? "true" : "false";
    }

    public static String valueOf(char c) {
        return new String(0, 1, new char[] { c });
    }

    public static String valueOf(int v) {
        return Integer.toString(v);
    }

    public static String valueOf(long v) {
        return Long.toString(v);
    }

    public static String valueOf(float v) {
        return Float.toString(v);
    }

    public static String valueOf(double v) {
        return Double.toString(v);
    }
}
