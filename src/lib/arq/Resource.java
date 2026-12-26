/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import java.io.InputStream;

// A file in the game's .jar
public final class Resource extends InputStream {
    private final int file;     // its number in the machine
    private final int size;
    private int at;
    private int mark;

    private Resource(int file) {
        this.file = file;
        size = size(file);
    }

    // null when there's no such file. A / in front of its name or none (some games write two)
    public static InputStream open(String name) {
        while (name.startsWith("/")) {
            name = name.substring(1);
        }
        int file = find(name);
        return file < 0 ? null : new Resource(file);
    }

    // All of a file
    public static byte[] whole(String name) throws IOException {
        InputStream in = open(name);
        if (in == null) {
            throw new IOException(name);
        }
        byte[] data = new byte[in.available()];
        in.read(data, 0, data.length);
        return data;
    }

    private static native int find(String name);

    private static native int size(int file);

    private static native void copy(int file, int from, byte[] into, int offset, int count);

    private final byte[] one = new byte[1];

    public synchronized int read() {
        if (at >= size) {
            return -1;
        }
        copy(file, at++, one, 0, 1);
        return one[0] & 0xff;
    }

    public synchronized int read(byte[] into, int offset, int count) {
        if (offset < 0 || count < 0 || offset > into.length - count) {
            throw new IndexOutOfBoundsException();
        }
        if (count == 0) {
            return 0;
        }
        if (at >= size) {
            return -1;
        }
        int n = count < size - at ? count : size - at;
        copy(file, at, into, offset, n);
        at += n;
        return n;
    }

    public synchronized long skip(long count) {
        int n = count <= 0 ? 0 : count < size - at ? (int) count : size - at;
        at += n;
        return n;
    }

    public synchronized int available() {
        return size - at;
    }

    public boolean markSupported() {
        return true;
    }

    public synchronized void mark(int limit) {
        mark = at;
    }

    public synchronized void reset() {
        at = mark;
    }
}
