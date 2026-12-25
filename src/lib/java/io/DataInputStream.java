/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

public class DataInputStream extends InputStream implements DataInput {
    protected InputStream in;

    public DataInputStream(InputStream in) {
        this.in = in;
    }

    public int read() throws IOException {
        return in.read();
    }

    public final int read(byte[] into) throws IOException {
        return in.read(into, 0, into.length);
    }

    public final int read(byte[] into, int offset, int count) throws IOException {
        return in.read(into, offset, count);
    }

    public final void readFully(byte[] into) throws IOException {
        readFully(into, 0, into.length);
    }

    public final void readFully(byte[] into, int offset, int count) throws IOException {
        if (count < 0) {
            throw new IndexOutOfBoundsException();
        }
        for (int n = 0; n < count;) {
            int got = in.read(into, offset + n, count - n);
            if (got < 0) {
                throw new EOFException();
            }
            n += got;
        }
    }

    public final int skipBytes(int count) throws IOException {
        int n = 0;
        while (n < count) {
            int gone = (int) in.skip(count - n);
            if (gone <= 0) {
                break;
            }
            n += gone;
        }
        return n;
    }

    public final boolean readBoolean() throws IOException {
        return readUnsignedByte() != 0;
    }

    public final byte readByte() throws IOException {
        return (byte) readUnsignedByte();
    }

    public final int readUnsignedByte() throws IOException {
        int b = in.read();
        if (b < 0) {
            throw new EOFException();
        }
        return b;
    }

    public final short readShort() throws IOException {
        return (short) readUnsignedShort();
    }

    public final int readUnsignedShort() throws IOException {
        int a = in.read();
        int b = in.read();
        if ((a | b) < 0) {
            throw new EOFException();
        }
        return a << 8 | b;
    }

    public final char readChar() throws IOException {
        return (char) readUnsignedShort();
    }

    public final int readInt() throws IOException {
        int a = in.read();
        int b = in.read();
        int c = in.read();
        int d = in.read();
        if ((a | b | c | d) < 0) {
            throw new EOFException();
        }
        return a << 24 | b << 16 | c << 8 | d;
    }

    public final long readLong() throws IOException {
        long high = readInt();
        return high << 32 | readInt() & 0xffffffffL;
    }

    public final float readFloat() throws IOException {
        return Float.intBitsToFloat(readInt());
    }

    public final double readDouble() throws IOException {
        return Double.longBitsToDouble(readLong());
    }

    public final String readUTF() throws IOException {
        return readUTF(this);
    }

    public static final String readUTF(DataInput in) throws IOException {
        int size = in.readUnsignedShort();
        byte[] bytes = new byte[size];
        in.readFully(bytes, 0, size);
        char[] chars = new char[size];
        int n = 0;
        for (int i = 0; i < size;) {
            int a = bytes[i++] & 0xff;
            if (a < 0x80) {
                chars[n++] = (char) a;
                continue;
            }
            int more = (a & 0xe0) == 0xc0 ? 1 : (a & 0xf0) == 0xe0 ? 2 : 0;
            if (more == 0 || i + more > size) {
                throw new UTFDataFormatException();
            }
            int c = a & 0x3f >> more;
            for (int k = 0; k < more; k++) {
                int b = bytes[i++];
                if ((b & 0xc0) != 0x80) {
                    throw new UTFDataFormatException();
                }
                c = c << 6 | b & 0x3f;
            }
            chars[n++] = (char) c;
        }
        return new String(chars, 0, n);
    }

    public long skip(long count) throws IOException {
        return in.skip(count);
    }

    public int available() throws IOException {
        return in.available();
    }

    public void close() throws IOException {
        in.close();
    }

    public synchronized void mark(int limit) {
        in.mark(limit);
    }

    public synchronized void reset() throws IOException {
        in.reset();
    }

    public boolean markSupported() {
        return in.markSupported();
    }
}
