/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

// The generator its description gives: 48 bits, times 0x5DEECE66D and 11 more
public class Random {
    private long seed;

    public Random() {
        this(System.currentTimeMillis());
    }

    public Random(long seed) {
        setSeed(seed);
    }

    public synchronized void setSeed(long seed) {
        this.seed = (seed ^ 0x5DEECE66DL) & (1L << 48) - 1;
    }

    protected synchronized int next(int bits) {
        seed = seed * 0x5DEECE66DL + 0xBL & (1L << 48) - 1;
        return (int) (seed >>> 48 - bits);
    }

    public int nextInt() {
        return next(32);
    }

    public int nextInt(int n) {
        if (n <= 0) {
            throw new IllegalArgumentException();
        }
        if ((n & -n) == n) {
            return (int) (n * (long) next(31) >> 31);
        }
        int bits;
        int v;
        do {    // (again when it's in the last part, that isn't whole)
            bits = next(31);
            v = bits % n;
        } while (bits - v + (n - 1) < 0);
        return v;
    }

    public long nextLong() {
        long high = next(32);
        return (high << 32) + next(32);
    }

    public float nextFloat() {
        return next(24) / (float) (1 << 24);
    }

    public double nextDouble() {
        long high = next(26);
        return ((high << 27) + next(27)) / (double) (1L << 53);
    }
}
