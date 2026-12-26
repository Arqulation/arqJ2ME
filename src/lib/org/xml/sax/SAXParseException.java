/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package org.xml.sax;

public class SAXParseException extends SAXException {
    private String publicId;
    private String systemId;
    private int line = -1;
    private int column = -1;

    public SAXParseException(String message, Locator locator) {
        super(message);
        if (locator != null) {
            publicId = locator.getPublicId();
            systemId = locator.getSystemId();
            line = locator.getLineNumber();
            column = locator.getColumnNumber();
        }
    }

    public String getPublicId() {
        return publicId;
    }

    public String getSystemId() {
        return systemId;
    }

    public int getLineNumber() {
        return line;
    }

    public int getColumnNumber() {
        return column;
    }
}
