/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

import java.security.MessageDigest;

// MD5 and SHA-1 of every length up to 200 bytes, given in pieces
public class Digests {
    public static void main(String[] args) throws Exception {
        String[] names = { "MD5", "SHA-1", "sha" };
        for (int n = 0; n < names.length; n++) {
            MessageDigest digest = MessageDigest.getInstance(names[n]);
            byte[] data = new byte[200], out = new byte[24];
            for (int length = 0; length <= data.length; length++) {
                for (int i = 0; i < length; i++) {
                    data[i] = (byte) (i * 31 + length);
                }
                digest.update(data, 0, length / 3);
                digest.update(data, length / 3, length - length / 3);
                int size = digest.digest(out, 2, 20);
                StringBuffer line = new StringBuffer(names[n] + " " + length + " " + size + " ");
                for (int i = 0; i < size; i++) {
                    line.append(Integer.toString((out[2 + i] & 255) + 256, 16).substring(1));
                }
                System.out.println(line.toString());
            }
            digest.update(data, 0, 9);
            digest.reset();
            digest.digest(out, 0, 20);
            System.out.println(out[0]);
        }
        try {
            MessageDigest.getInstance("none");
        } catch (java.security.NoSuchAlgorithmException e) {
            System.out.println("no such");
        }
    }
}
