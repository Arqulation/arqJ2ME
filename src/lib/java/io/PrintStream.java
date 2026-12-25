/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.io;

public class PrintStream extends OutputStream {
    private final OutputStream out;
    private boolean failed;

    public PrintStream(OutputStream out) {
        if (out == null) {
            throw new NullPointerException();
        }
        this.out = out;
    }

    public void write(int b) {
        try {
            out.write(b);
        } catch (IOException e) {
            failed = true;
        }
    }

    public void write(byte[] bytes, int offset, int count) {
        try {
            out.write(bytes, offset, count);
        } catch (IOException e) {
            failed = true;
        }
    }

    public void flush() {
        try {
            out.flush();
        } catch (IOException e) {
            failed = true;
        }
    }

    public void close() {
        try {
            out.close();
        } catch (IOException e) {
            failed = true;
        }
    }

    public boolean checkError() {
        flush();
        return failed;
    }

    protected void setError() {
        failed = true;
    }

    public void print(String text) {
        byte[] bytes = String.valueOf((Object) text).getBytes();
        write(bytes, 0, bytes.length);
    }

    public void print(boolean v) {
        print(String.valueOf(v));
    }

    public void print(char v) {
        print(String.valueOf(v));
    }

    public void print(int v) {
        print(String.valueOf(v));
    }

    public void print(long v) {
        print(String.valueOf(v));
    }

    public void print(float v) {
        print(String.valueOf(v));
    }

    public void print(double v) {
        print(String.valueOf(v));
    }

    public void print(char[] v) {
        print(String.valueOf(v));
    }

    public void print(Object v) {
        print(String.valueOf(v));
    }

    public void println() {
        print("\n");
    }

    public synchronized void println(String text) {
        print(String.valueOf((Object) text).concat("\n"));
    }

    public void println(boolean v) {
        println(String.valueOf(v));
    }

    public void println(char v) {
        println(String.valueOf(v));
    }

    public void println(int v) {
        println(String.valueOf(v));
    }

    public void println(long v) {
        println(String.valueOf(v));
    }

    public void println(float v) {
        println(String.valueOf(v));
    }

    public void println(double v) {
        println(String.valueOf(v));
    }

    public void println(char[] v) {
        println(String.valueOf(v));
    }

    public void println(Object v) {
        println(String.valueOf(v));
    }
}
