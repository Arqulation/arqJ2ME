/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

public class UUID {
    private final String digits;

    public UUID(long uuidValue) {
        this(Long.toString(uuidValue, 16), true);
    }

    public UUID(String uuidValue, boolean shortUUID) {
        if (uuidValue == null) {
            throw new NullPointerException();
        }
        String zeros = "00000000000000000000000000000000";
        String all = shortUUID ? uuidValue + "00001000800000805f9b34fb" : uuidValue;
        if (uuidValue.length() == 0 || all.length() > 32) {
            throw new IllegalArgumentException();
        }
        digits = (zeros.substring(all.length()) + all).toUpperCase();
    }

    public String toString() {
        return digits;
    }

    public boolean equals(Object value) {
        return value instanceof UUID && ((UUID) value).digits.equals(digits);
    }

    public int hashCode() {
        return digits.hashCode();
    }
}
