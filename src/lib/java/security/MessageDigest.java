/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.security;

import arq.Digest;

public abstract class MessageDigest {
    protected MessageDigest() {
    }

    public static MessageDigest getInstance(String algorithm) throws NoSuchAlgorithmException {
        String name = algorithm.toUpperCase();
        if (name.equals("MD5")) {
            return new Digest(true);
        }
        if (name.equals("SHA-1") || name.equals("SHA1") || name.equals("SHA")) {
            return new Digest(false);
        }
        throw new NoSuchAlgorithmException(algorithm);
    }

    public abstract void update(byte[] input, int offset, int len);

    public abstract int digest(byte[] buf, int offset, int len) throws DigestException;

    public abstract void reset();
}
