/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public final class StringBuffer {
    private char[] value;
    private int count;
    private boolean shared;     // a string has the characters: they're copied before they change

    public StringBuffer() {
        this(16);
    }

    public StringBuffer(int length) {
        value = new char[length];
    }

    public StringBuffer(String text) {
        this(text.length() + 16);
        append(text);
    }

    public synchronized int length() {
        return count;
    }

    public synchronized int capacity() {
        return value.length;
    }

    public synchronized void ensureCapacity(int least) {
        if (least > value.length) {
            grow(least);
        }
    }

    private void grow(int least) {
        int room = value.length * 2 + 2;
        char[] more = new char[room < least ? least : room];
        System.arraycopy(value, 0, more, 0, count);
        value = more;
        shared = false;
    }

    // Before the characters change: they're this buffer's alone, with room for so many
    private void change(int room) {
        if (room > value.length) {
            grow(room);
        } else if (shared) {
            char[] copy = new char[value.length];
            System.arraycopy(value, 0, copy, 0, count);
            value = copy;
            shared = false;
        }
    }

    public synchronized void setLength(int length) {
        if (length < 0) {
            throw new StringIndexOutOfBoundsException(length);
        }
        change(length);
        for (int i = count; i < length; i++) {
            value[i] = 0;
        }
        for (int i = length; i < count; i++) {
            value[i] = 0;
        }
        count = length;
    }

    private void check(int index) {
        if (index < 0 || index >= count) {
            throw new StringIndexOutOfBoundsException(index);
        }
    }

    public synchronized char charAt(int index) {
        check(index);
        return value[index];
    }

    public synchronized void setCharAt(int index, char c) {
        check(index);
        change(count);
        value[index] = c;
    }

    public synchronized void getChars(int from, int to, char[] into, int at) {
        if (from < 0 || to > count || from > to) {
            throw new StringIndexOutOfBoundsException(from < 0 ? from : to);
        }
        System.arraycopy(value, from, into, at, to - from);
    }

    public synchronized StringBuffer append(Object o) {
        return append(String.valueOf(o));
    }

    public synchronized StringBuffer append(String text) {
        if (text == null) {
            text = "null";
        }
        int length = text.length();
        change(count + length);
        text.getChars(0, length, value, count);
        count += length;
        return this;
    }

    public synchronized StringBuffer append(char[] chars) {
        return append(chars, 0, chars.length);
    }

    public synchronized StringBuffer append(char[] chars, int from, int length) {
        change(count + length);
        System.arraycopy(chars, from, value, count, length);
        count += length;
        return this;
    }

    public synchronized StringBuffer append(boolean v) {
        return append(v ? "true" : "false");
    }

    public synchronized StringBuffer append(char c) {
        change(count + 1);
        value[count++] = c;
        return this;
    }

    public synchronized StringBuffer append(int v) {
        return append(Integer.toString(v));
    }

    public synchronized StringBuffer append(long v) {
        return append(Long.toString(v));
    }

    public synchronized StringBuffer append(float v) {
        return append(Float.toString(v));
    }

    public synchronized StringBuffer append(double v) {
        return append(Double.toString(v));
    }

    public synchronized StringBuffer delete(int from, int to) {
        if (to > count) {
            to = count;
        }
        if (from < 0 || from > to) {
            throw new StringIndexOutOfBoundsException(from);
        }
        change(count);
        System.arraycopy(value, to, value, from, count - to);
        count -= to - from;
        return this;
    }

    public synchronized StringBuffer deleteCharAt(int index) {
        check(index);
        return delete(index, index + 1);
    }

    public synchronized StringBuffer insert(int at, String text) {
        if (at < 0 || at > count) {
            throw new StringIndexOutOfBoundsException(at);
        }
        if (text == null) {
            text = "null";
        }
        int length = text.length();
        change(count + length);
        System.arraycopy(value, at, value, at + length, count - at);
        text.getChars(0, length, value, at);
        count += length;
        return this;
    }

    public synchronized StringBuffer insert(int at, Object o) {
        return insert(at, String.valueOf(o));
    }

    public synchronized StringBuffer insert(int at, char[] chars) {
        return insert(at, String.valueOf(chars));
    }

    public StringBuffer insert(int at, boolean v) {
        return insert(at, String.valueOf(v));
    }

    public synchronized StringBuffer insert(int at, char c) {
        return insert(at, String.valueOf(c));
    }

    public StringBuffer insert(int at, int v) {
        return insert(at, String.valueOf(v));
    }

    public StringBuffer insert(int at, long v) {
        return insert(at, String.valueOf(v));
    }

    public StringBuffer insert(int at, float v) {
        return insert(at, String.valueOf(v));
    }

    public StringBuffer insert(int at, double v) {
        return insert(at, String.valueOf(v));
    }

    public synchronized StringBuffer reverse() {
        change(count);
        for (int i = 0, j = count - 1; i < j; i++, j--) {
            char c = value[i];
            value[i] = value[j];
            value[j] = c;
        }
        return this;
    }

    public synchronized String toString() {
        shared = true;
        return new String(0, count, value);
    }
}
