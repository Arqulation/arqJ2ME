/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.xml.rpc;

public class Type {
    public static final Type BOOLEAN = new Type(0), BYTE = new Type(1), SHORT = new Type(2), INT = new Type(3), LONG = new Type(4),
        FLOAT = new Type(5), DOUBLE = new Type(6), STRING = new Type(7);

    public final int value;

    Type(int value) {
        this.value = value;
    }
}
