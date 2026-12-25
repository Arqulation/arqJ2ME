/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public class Runtime {
    private static final Runtime ONLY = new Runtime();

    private Runtime() {
    }

    public static Runtime getRuntime() {
        return ONLY;
    }

    public void exit(int status) {
        System.exit(status);
    }

    public native long freeMemory();

    public native long totalMemory();

    public native void gc();
}
