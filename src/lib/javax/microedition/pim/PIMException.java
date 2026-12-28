/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.pim;

public class PIMException extends Exception {
    public static final int FEATURE_NOT_SUPPORTED = 0, GENERAL_ERROR = 1, LIST_CLOSED = 2, LIST_NOT_ACCESSIBLE = 3, MAX_CATEGORIES_EXCEEDED = 4, UNSUPPORTED_VERSION = 5;
    public static final int UPDATE_ERROR = 6;

    private final int reason;

    public PIMException() {
        reason = GENERAL_ERROR;
    }

    public PIMException(String detail) {
        super(detail);
        reason = GENERAL_ERROR;
    }

    public PIMException(String detail, int reason) {
        super(detail);
        this.reason = reason;
    }

    public int getReason() {
        return reason;
    }
}
