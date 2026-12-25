/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public class Throwable {
    private String message;
    private int[] trace;    // where it was made, for the log (support.c)

    public Throwable() {
        fill();
    }

    public Throwable(String message) {
        this.message = message;
        fill();
    }

    private native void fill();

    public String getMessage() {
        return message;
    }

    public String toString() {
        String text = getMessage();
        return text == null ? getClass().getName() : getClass().getName() + ": " + text;
    }

    public native void printStackTrace();
}
