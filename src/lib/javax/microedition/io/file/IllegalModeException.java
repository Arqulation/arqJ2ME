/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Made by tools/exceptions.py

package javax.microedition.io.file;

public class IllegalModeException extends RuntimeException {
    public IllegalModeException() {
    }

    public IllegalModeException(String message) {
        super(message);
    }
}
