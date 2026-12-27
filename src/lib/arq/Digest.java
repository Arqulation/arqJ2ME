/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.security.DigestException;
import java.security.MessageDigest;

// MD5 (RFC 1321) and SHA-1 (FIPS 180): both take 64 bytes at a time, and end with a 1 bit and the length
public final class Digest extends MessageDigest {
    // 2^32 times the sines of 1 to 64
    private static final int[] SINES = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    private static final byte[] TURNS = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };

    private final boolean md5;
    private final int[] state = new int[5], words = new int[80];
    private final byte[] block = new byte[64];
    private long length;

    public Digest(boolean md5) {
        this.md5 = md5;
        reset();
    }

    public void reset() {
        state[0] = 0x67452301;
        state[1] = 0xefcdab89;
        state[2] = 0x98badcfe;
        state[3] = 0x10325476;
        state[4] = 0xc3d2e1f0;
        length = 0;
    }

    public void update(byte[] input, int offset, int len) {
        if (offset < 0 || len < 0 || len > input.length - offset) {
            throw new IllegalArgumentException();
        }
        while (len > 0) {
            int at = (int) length & 63, n = Math.min(64 - at, len);
            System.arraycopy(input, offset, block, at, n);
            length += n;
            offset += n;
            len -= n;
            if (at + n == 64) {
                mix();
            }
        }
    }

    public int digest(byte[] buf, int offset, int len) throws DigestException {
        int size = md5 ? 16 : 20;
        if (offset < 0 || len < size || offset > buf.length - size) {
            throw new DigestException();
        }
        long bits = length * 8;
        byte[] end = new byte[((int) length & 63) < 56 ? 64 - ((int) length & 63) : 128 - ((int) length & 63)];
        end[0] = (byte) 128;
        for (int i = 0; i < 8; i++) {
            end[end.length - 8 + i] = (byte) (bits >>> (md5 ? i : 7 - i) * 8);
        }
        update(end, 0, end.length);
        for (int i = 0; i < size; i++) {
            buf[offset + i] = (byte) (state[i >> 2] >>> (md5 ? i & 3 : 3 - (i & 3)) * 8);
        }
        reset();
        return size;
    }

    private void mix() {
        int[] w = words;
        for (int i = 0; i < 16; i++) {
            int a = block[4 * i] & 255, b = block[4 * i + 1] & 255, c = block[4 * i + 2] & 255, d = block[4 * i + 3] & 255;
            w[i] = md5 ? d << 24 | c << 16 | b << 8 | a : a << 24 | b << 16 | c << 8 | d;
        }
        int a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
        if (md5) {
            for (int i = 0; i < 64; i++) {
                int f, k;
                if (i < 16) {
                    f = b & c | ~b & d;
                    k = i;
                } else if (i < 32) {
                    f = d & b | ~d & c;
                    k = 5 * i + 1;
                } else if (i < 48) {
                    f = b ^ c ^ d;
                    k = 3 * i + 5;
                } else {
                    f = c ^ (b | ~d);
                    k = 7 * i;
                }
                int t = a + f + SINES[i] + w[k & 15], by = TURNS[(i >> 4) * 4 + (i & 3)];
                a = d;
                d = c;
                c = b;
                b += t << by | t >>> 32 - by;
            }
        } else {
            for (int i = 16; i < 80; i++) {
                int t = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
                w[i] = t << 1 | t >>> 31;
            }
            for (int i = 0; i < 80; i++) {
                int f = i < 20 ? (b & c | ~b & d) + 0x5a827999 : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1
                    : i < 60 ? (b & c | b & d | c & d) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
                int t = (a << 5 | a >>> 27) + f + e + w[i];
                e = d;
                d = c;
                c = b << 30 | b >>> 2;
                b = a;
                a = t;
            }
            state[4] += e;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    }
}
