/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

public class ByteArrayInputStream extends InputStream {
    protected byte[] buf;
    protected int pos;
    protected int mark;
    protected int count;

    public ByteArrayInputStream(byte[] bytes) {
        buf = bytes;
        count = bytes.length;
    }

    public ByteArrayInputStream(byte[] bytes, int offset, int length) {
        buf = bytes;
        pos = mark = offset;
        count = offset + length < bytes.length ? offset + length : bytes.length;
    }

    public synchronized int read() {
        return pos < count ? buf[pos++] & 0xff : -1;
    }

    public synchronized int read(byte[] into, int offset, int length) {
        if (offset < 0 || length < 0 || offset > into.length - length) {
            throw new IndexOutOfBoundsException();
        }
        if (pos >= count) {
            return -1;
        }
        int n = length < count - pos ? length : count - pos;
        if (n > 0) {
            System.arraycopy(buf, pos, into, offset, n);
            pos += n;
        }
        return n;
    }

    public synchronized long skip(long length) {
        long n = length < 0 ? 0 : length < count - pos ? length : count - pos;
        pos += (int) n;
        return n;
    }

    public synchronized int available() {
        return count - pos;
    }

    public boolean markSupported() {
        return true;
    }

    public void mark(int limit) {
        mark = pos;
    }

    public synchronized void reset() {
        pos = mark;
    }

    public synchronized void close() throws IOException {
    }
}
