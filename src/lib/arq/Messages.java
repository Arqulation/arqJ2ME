/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import java.util.Date;
import javax.wireless.messaging.BinaryMessage;
import javax.wireless.messaging.Message;
import javax.wireless.messaging.MessageConnection;
import javax.wireless.messaging.MessageListener;
import javax.wireless.messaging.TextMessage;

// Text messages: they can be written, but there's no signal to send them, and none come
public final class Messages implements MessageConnection {
    private static final class Written implements TextMessage, BinaryMessage {
        private String address;
        private String text;
        private byte[] data;

        Written(String address) {
            this.address = address;
        }

        public String getAddress() {
            return address;
        }

        public void setAddress(String addr) {
            address = addr;
        }

        public Date getTimestamp() {
            return null;
        }

        public String getPayloadText() {
            return text;
        }

        public void setPayloadText(String data) {
            text = data;
        }

        public byte[] getPayloadData() {
            return data;
        }

        public void setPayloadData(byte[] data) {
            this.data = data;
        }
    }

    private final String address;       // null when it's for messages to come
    private boolean closed;

    // Of sms://number:port, or sms://:port
    public Messages(String name) {
        String rest = name.substring(name.indexOf("://") + 3);
        address = rest.startsWith(":") ? null : name;
    }

    public Message newMessage(String type) {
        return newMessage(type, address);
    }

    public Message newMessage(String type, String address) {
        if (type == null || !type.equals(TEXT_MESSAGE) && !type.equals(BINARY_MESSAGE)) {
            throw new IllegalArgumentException();
        }
        return new Written(address);
    }

    public void send(Message msg) throws IOException {
        if (msg == null) {
            throw new NullPointerException();
        }
        throw new IOException("no signal");
    }

    public synchronized Message receive() throws IOException {
        while (!closed) {
            try {
                wait();
            } catch (InterruptedException e) {
                break;
            }
        }
        throw new IOException();
    }

    public void setMessageListener(MessageListener l) throws IOException {
        if (closed || address != null) {
            throw new IOException();
        }
    }

    public int numberOfSegments(Message msg) {
        return 1;
    }

    public synchronized void close() {
        closed = true;
        notifyAll();
    }
}
