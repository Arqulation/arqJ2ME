/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package org.xml.sax;

public interface DTDHandler {
    void notationDecl(String name, String publicId, String systemId) throws SAXException;

    void unparsedEntityDecl(String name, String publicId, String systemId, String notationName) throws SAXException;
}
