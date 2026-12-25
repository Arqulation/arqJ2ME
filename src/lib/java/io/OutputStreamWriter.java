/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

import arq.Encoding;

public class OutputStreamWriter extends Writer {
    private OutputStream out;
    private int encoding;

    public OutputStreamWriter(OutputStream out) {
        super(out);
        this.out = out;
        encoding = Encoding.LATIN;
    }

    public OutputStreamWriter(OutputStream out, String encoding) throws UnsupportedEncodingException {
        super(out);
        this.out = out;
        this.encoding = Encoding.find(encoding);
    }

    public void write(char[] chars, int offset, int count) throws IOException {
        if (out == null) {
            throw new IOException("closed");
        }
        if (offset < 0 || count < 0 || offset > chars.length - count) {
            throw new IndexOutOfBoundsException();
        }
        out.write(Encoding.encode(chars, offset, count, encoding));
        if (encoding == Encoding.UTF16 && count > 0) {
            encoding = Encoding.UTF16_BIG;  // (the mark only at the start)
        }
    }

    public void flush() throws IOException {
        if (out != null) {
            out.flush();
        }
    }

    public void close() throws IOException {
        if (out != null) {
            out.flush();
            out.close();
            out = null;
        }
    }
}
