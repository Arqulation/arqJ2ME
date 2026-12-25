/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// A few kinds of work, each some millions of bytecodes, for timing the machine
public class Speed {
    static int sieve(int n) {
        boolean[] gone = new boolean[n];
        int count = 0;
        for (int i = 2; i < n; i++) {
            if (!gone[i]) {
                count++;
                for (int k = i + i; k < n; k += i) {
                    gone[k] = true;
                }
            }
        }
        return count;
    }

    static int fib(int n) {
        return n < 2 ? n : fib(n - 1) + fib(n - 2);
    }

    int x;
    int y;

    void step(int i) {
        x += y ^ i;
        y = x * 5 - (y >> 2);
    }

    static int fields(int n) {
        Speed s = new Speed();
        for (int i = 0; i < n; i++) {
            s.step(i);
        }
        return s.x ^ s.y;
    }

    // As a game draws: a tile map into a picture of its own
    static int pixels(int rounds) {
        int[] screen = new int[128 * 128];
        byte[] map = new byte[16 * 16];
        int[][] tiles = new int[4][64];
        for (int i = 0; i < 256; i++) {
            map[i] = (byte) (i * 7 & 3);
            tiles[i & 3][i >> 2] = i * 0x10305;
        }
        for (int r = 0; r < rounds; r++) {
            for (int y = 0; y < 128; y++) {
                for (int x = 0; x < 128; x++) {
                    int[] tile = tiles[map[(y >> 3) * 16 + (x >> 3)]];
                    screen[y * 128 + x] = tile[(y & 7) * 8 + (x + r & 7)];
                }
            }
        }
        int sum = 0;
        for (int i = 0; i < screen.length; i++) {
            sum = sum * 31 + screen[i];
        }
        return sum;
    }

    static int strings(int n) {
        int sum = 0;
        for (int i = 0; i < n; i++) {
            StringBuffer b = new StringBuffer();
            b.append("score ").append(i).append('/').append(n);
            sum += b.toString().hashCode();
        }
        return sum;
    }

    public static void main(String[] args) {
        String which = args.length > 0 ? args[0] : "";
        if (which.length() == 0 || which.equals("sieve")) {
            System.out.println("sieve " + sieve(3000000));
        }
        if (which.length() == 0 || which.equals("calls")) {
            System.out.println("calls " + fib(30));
        }
        if (which.length() == 0 || which.equals("fields")) {
            System.out.println("fields " + fields(4000000));
        }
        if (which.length() == 0 || which.equals("pixels")) {
            System.out.println("pixels " + pixels(120));
        }
        if (which.length() == 0 || which.equals("strings")) {
            System.out.println("strings " + strings(60000));
        }
    }
}
