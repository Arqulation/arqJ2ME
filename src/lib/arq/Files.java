/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

// The phone's files as src/phone/files.c keeps them, by their whole path: "root1/folder/", "root1/folder/file"
final class Files {
    static final String ROOT = "root1/";

    private Files() {
    }

    // Its length, or for 1 whether it's hidden; -1 when it isn't there
    static native int about(String path, int what);

    // All the bytes there are for files, 0 when the phone has none; or for 1 those in use
    static native int room(int what);

    static native long time(String path);

    // null past the last
    static native String name(int n);

    static native boolean make(String path);

    static native void remove(String path);

    static native boolean rename(String path, String to);

    static native void hide(String path, boolean hidden);

    // 0 at the end, -1 when it's gone
    static native int read(String path, int at, byte[] into, int from, int count);

    static native boolean write(String path, int at, byte[] data, int from, int count);

    static native void cut(String path, int length);
}
