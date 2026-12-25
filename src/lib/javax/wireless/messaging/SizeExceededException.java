/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.wireless.messaging;

import java.io.IOException;

public class SizeExceededException extends IOException {
    public SizeExceededException(String reason) {
        super(reason);
    }
}
