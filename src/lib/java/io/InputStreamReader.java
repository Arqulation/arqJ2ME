/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

import arq.Encoding;

public class InputStreamReader extends Reader {
    private InputStream in;
    private final int encoding;
    private boolean little;     // which way round UTF-16 is
    private boolean begun;
    private int second = -1;    // the other half of a character past the 16-bit ones

    public InputStreamReader(InputStream in) {
        super(in);
        this.in = in;
        encoding = Encoding.LATIN;
    }

    public InputStreamReader(InputStream in, String encoding) throws UnsupportedEncodingException {
        super(in);
        this.in = in;
        this.encoding = Encoding.find(encoding);
        little = this.encoding == Encoding.UTF16_LITTLE;
    }

    private int pair() throws IOException {
        int a = in.read();
        int b = in.read();
        return (a | b) < 0 ? -1 : little ? b << 8 | a : a << 8 | b;
    }

    public int read() throws IOException {
        if (in == null) {
            throw new IOException("closed");
        }
        if (second >= 0) {
            int c = second;
            second = -1;
            return c;
        }
        if (encoding == Encoding.LATIN || encoding == Encoding.ASCII) {
            return in.read();
        }
        if (Encoding.hasTable(encoding)) {
            int a = in.read();
            if (a >= 0 && Encoding.isFirst(a, encoding)) {
                int b = in.read();
                return b < 0 ? 0xfffd : Encoding.letterOf(a << 8 | b, encoding);
            }
            return a < 0 ? a : Encoding.letterOf(a, encoding);
        }
        if (encoding != Encoding.UTF8) {
            int c = pair();
            if (!begun && encoding == Encoding.UTF16 && (c == 0xfeff || c == 0xfffe)) {
                little = c == 0xfffe;
                c = pair();
            }
            begun = true;
            return c;
        }
        int a = in.read();
        if (a < 0x80) {
            return a;
        }
        int more = a >= 0xc0 && a < 0xe0 ? 1 : a >= 0xe0 && a < 0xf0 ? 2 : a >= 0xf0 && a < 0xf8 ? 3 : 0;
        int c = a & 0x3f >> more;
        for (int k = 0; k < more; k++) {
            int b = in.read();
            if ((b & 0xc0) != 0x80 || b < 0) {
                return 0xfffd;
            }
            c = c << 6 | b & 0x3f;
        }
        if (c >= 0x10000) {
            second = 0xdc00 + (c & 0x3ff);
            return 0xd800 + (c - 0x10000 >> 10);
        }
        return more == 0 ? 0xfffd : c;
    }

    public int read(char[] into, int offset, int count) throws IOException {
        if (offset < 0 || count < 0 || offset > into.length - count) {
            throw new IndexOutOfBoundsException();
        }
        int n = 0;
        while (n < count) {
            int c = read();
            if (c < 0) {
                return n == 0 ? -1 : n;
            }
            into[offset + n++] = (char) c;
        }
        return n;
    }

    public boolean ready() throws IOException {
        if (in == null) {
            throw new IOException("closed");
        }
        return second >= 0 || in.available() > 0;
    }

    public void close() throws IOException {
        if (in != null) {
            in.close();
            in = null;
        }
    }
}
