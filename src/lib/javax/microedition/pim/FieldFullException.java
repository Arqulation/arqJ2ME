/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.pim;

public class FieldFullException extends RuntimeException {
    private final int field;

    public FieldFullException() {
        field = -1;
    }

    public FieldFullException(String detail) {
        super(detail);
        field = -1;
    }

    public FieldFullException(String detail, int field) {
        super(detail);
        this.field = field;
    }

    public int getField() {
        return field;
    }
}
