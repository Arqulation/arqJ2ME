/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package org.xml.sax;

import java.io.InputStream;
import java.io.Reader;

public class InputSource {
    private String publicId;
    private String systemId;
    private String encoding;
    private InputStream bytes;
    private Reader characters;

    public InputSource() {
    }

    public InputSource(String systemId) {
        this.systemId = systemId;
    }

    public InputSource(InputStream bytes) {
        this.bytes = bytes;
    }

    public InputSource(Reader characters) {
        this.characters = characters;
    }

    public void setPublicId(String publicId) {
        this.publicId = publicId;
    }

    public String getPublicId() {
        return publicId;
    }

    public void setSystemId(String systemId) {
        this.systemId = systemId;
    }

    public String getSystemId() {
        return systemId;
    }

    public void setByteStream(InputStream bytes) {
        this.bytes = bytes;
    }

    public InputStream getByteStream() {
        return bytes;
    }

    public void setEncoding(String encoding) {
        this.encoding = encoding;
    }

    public String getEncoding() {
        return encoding;
    }

    public void setCharacterStream(Reader characters) {
        this.characters = characters;
    }

    public Reader getCharacterStream() {
        return characters;
    }
}
