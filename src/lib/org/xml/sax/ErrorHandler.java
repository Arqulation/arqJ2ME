/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package org.xml.sax;

public interface ErrorHandler {
    void warning(SAXParseException e) throws SAXException;

    void error(SAXParseException e) throws SAXException;

    void fatalError(SAXParseException e) throws SAXException;
}
