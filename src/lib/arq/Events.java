/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.util.Vector;

// What the events thread has to do besides the screen's work: telling listeners
public final class Events {
    private static final Vector TASKS = new Vector();

    private Events() {
    }

    public static void add(Runnable r) {
        TASKS.addElement(r);
        Phone.unpark();
    }

    // The next one; false when there's none
    public static boolean run() {
        Runnable r;
        synchronized (TASKS) {
            if (TASKS.isEmpty()) {
                return false;
            }
            r = (Runnable) TASKS.elementAt(0);
            TASKS.removeElementAt(0);
        }
        r.run();
        return true;
    }
}
