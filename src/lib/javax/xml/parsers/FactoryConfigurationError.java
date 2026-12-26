/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Made by tools/exceptions.py

package javax.xml.parsers;

public class FactoryConfigurationError extends Error {
    public FactoryConfigurationError() {
    }

    public FactoryConfigurationError(String message) {
        super(message);
    }
}
