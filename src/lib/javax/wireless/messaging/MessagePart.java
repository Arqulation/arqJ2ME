/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.wireless.messaging;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.InputStream;

public class MessagePart {
    private final byte[] data;
    private final String type;
    private final String id;
    private final String location;
    private final String encoding;

    public MessagePart(byte[] contents, int offset, int length, String mimeType, String contentId, String contentLocation, String enc)
            throws SizeExceededException {
        if (mimeType == null || contentId == null) {
            throw new IllegalArgumentException();
        }
        data = new byte[contents == null ? 0 : length];
        if (contents != null) {
            System.arraycopy(contents, offset, data, 0, length);
        }
        type = mimeType;
        id = contentId;
        location = contentLocation;
        encoding = enc;
    }

    public MessagePart(byte[] contents, String mimeType, String contentId, String contentLocation, String enc) throws SizeExceededException {
        this(contents, 0, contents == null ? 0 : contents.length, mimeType, contentId, contentLocation, enc);
    }

    public byte[] getContent() {
        byte[] copy = new byte[data.length];
        System.arraycopy(data, 0, copy, 0, copy.length);
        return copy;
    }

    public InputStream getContentAsStream() {
        return new ByteArrayInputStream(data);
    }

    public String getContentID() {
        return id;
    }

    public String getContentLocation() {
        return location;
    }

    public String getEncoding() {
        return encoding;
    }

    public int getLength() {
        return data.length;
    }

    public String getMIMEType() {
        return type;
    }
}
