/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

public abstract class InputStream {
    public InputStream() {
    }

    public abstract int read() throws IOException;

    public int read(byte[] into) throws IOException {
        return read(into, 0, into.length);
    }

    public int read(byte[] into, int offset, int count) throws IOException {
        if (offset < 0 || count < 0 || offset > into.length - count) {
            throw new IndexOutOfBoundsException();
        }
        if (count == 0) {
            return 0;
        }
        int b = read();
        if (b < 0) {
            return -1;
        }
        int n = 0;
        try {
            for (;;) {
                into[offset + n++] = (byte) b;
                if (n >= count) {
                    break;
                }
                b = read();
                if (b < 0) {
                    break;
                }
            }
        } catch (IOException e) {
            // (what came before it is given now, and the next read meets it again)
        }
        return n;
    }

    public long skip(long count) throws IOException {
        long n = 0;
        while (n < count && read() >= 0) {
            n++;
        }
        return n;
    }

    public int available() throws IOException {
        return 0;
    }

    public void close() throws IOException {
    }

    public synchronized void mark(int limit) {
    }

    public synchronized void reset() throws IOException {
        throw new IOException("mark/reset not supported");
    }

    public boolean markSupported() {
        return false;
    }
}
