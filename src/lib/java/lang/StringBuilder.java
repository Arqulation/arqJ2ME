/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

// Not CLDC's: what today's javac joins strings with, for the class library's own code and the tests
public final class StringBuilder {
    private final StringBuffer buffer = new StringBuffer();

    public StringBuilder append(Object o) {
        buffer.append(o);
        return this;
    }

    public StringBuilder append(String text) {
        buffer.append(text);
        return this;
    }

    public StringBuilder append(boolean v) {
        buffer.append(v);
        return this;
    }

    public StringBuilder append(char v) {
        buffer.append(v);
        return this;
    }

    public StringBuilder append(int v) {
        buffer.append(v);
        return this;
    }

    public StringBuilder append(long v) {
        buffer.append(v);
        return this;
    }

    public StringBuilder append(float v) {
        buffer.append(v);
        return this;
    }

    public StringBuilder append(double v) {
        buffer.append(v);
        return this;
    }

    public String toString() {
        return buffer.toString();
    }
}
