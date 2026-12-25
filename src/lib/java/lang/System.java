/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

import arq.Console;
import arq.Properties;
import java.io.PrintStream;

public final class System {
    public static final PrintStream out = new PrintStream(new Console());
    public static final PrintStream err = out;

    private System() {
    }

    public static native long currentTimeMillis();

    public static native void arraycopy(Object from, int at, Object to, int toAt, int count);

    public static native int identityHashCode(Object o);

    public static native void exit(int status);

    public static native void gc();

    public static String getProperty(String key) {
        if (key.length() == 0) {
            throw new IllegalArgumentException();
        }
        return Properties.get(key);
    }
}
