/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp;

public class NotAllowedException extends Exception {
    public NotAllowedException() {
    }

    public NotAllowedException(String message) {
        super(message);
    }
}
