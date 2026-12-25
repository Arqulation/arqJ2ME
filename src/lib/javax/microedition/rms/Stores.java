/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.rms;

// The stores as src/phone/store.c keeps them, by name
final class Stores {
    static final int SIZE = 0;
    static final int VERSION = 1;
    static final int NEXT = 2;
    static final int COUNT = 3;
    static final int FREE = 4;

    private Stores() {
    }

    // 1 when it's there, or was made; 0 when it isn't; -1 for no room
    static native int open(String name, boolean make);

    static native boolean delete(String name);

    // null past the last
    static native String name(int n);

    static native int about(String name, int what);

    static native long time(String name);

    // A new record when the id is 0. Its id, 0 when there's no such one, -1 for no room
    static native int write(String name, int id, byte[] data, int from, int count);

    static native int size(String name, int id);

    static native void read(String name, int id, byte[] into, int at);

    static native boolean remove(String name, int id);

    static native int[] ids(String name);
}
