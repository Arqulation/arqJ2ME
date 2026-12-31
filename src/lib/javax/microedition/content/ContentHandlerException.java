/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

import java.io.IOException;

public class ContentHandlerException extends IOException {
    public static final int NO_REGISTERED_HANDLER = 1, TYPE_UNKNOWN = 2, AMBIGUOUS = 3;

    private final int code;

    public ContentHandlerException(String reason, int code) {
        super(reason);
        if (code < NO_REGISTERED_HANDLER || code > AMBIGUOUS) {
            throw new IllegalArgumentException();
        }
        this.code = code;
    }

    public int getErrorCode() {
        return code;
    }
}
