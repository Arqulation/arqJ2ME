/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public class Object {
    public Object() {
    }

    public final native Class getClass();

    public native int hashCode();

    public boolean equals(Object other) {
        return this == other;
    }

    public String toString() {
        return getClass().getName() + "@" + Integer.toHexString(hashCode());
    }

    public final native void notify();

    public final native void notifyAll();

    // (0 waits for a notify however long it takes)
    private native void wait0(long ms) throws InterruptedException;

    public final void wait(long ms) throws InterruptedException {
        if (ms < 0) {
            throw new IllegalArgumentException();
        }
        wait0(ms);
    }

    public final void wait(long ms, int nanos) throws InterruptedException {
        if (ms < 0 || nanos < 0 || nanos > 999999) {
            throw new IllegalArgumentException();
        }
        wait0(nanos > 0 ? ms + 1 : ms);
    }

    public final void wait() throws InterruptedException {
        wait0(0);
    }
}
