/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

import java.io.IOException;
import javax.microedition.io.Connection;
import javax.microedition.io.Connector;

public final class Invocation {
    public static final int INIT = 1, ACTIVE = 2, WAITING = 3, HOLD = 4, OK = 5, CANCELLED = 6, ERROR = 7, INITIATED = 8;

    private String url, type, id, action;
    private boolean answered;
    private String[] args = new String[0];
    private byte[] data = new byte[0];

    public Invocation() {
        this(null);
    }

    public Invocation(String url) {
        this(url, null);
    }

    public Invocation(String url, String type) {
        this(url, type, null);
    }

    public Invocation(String url, String type, String id) {
        this(url, type, id, true, null);
    }

    public Invocation(String url, String type, String id, boolean responseRequired, String action) {
        this.url = url;
        this.type = type;
        this.id = id;
        this.action = action;
        answered = responseRequired;
    }

    // (What the registry asks before it looks for another program)
    void check() {
        if (url == null && type == null && id == null && action == null) {
            throw new IllegalArgumentException();
        }
        for (int i = 0; i < args.length; i++) {
            if (args[i] == null) {
                throw new IllegalArgumentException();
            }
        }
    }

    public void setArgs(String[] args) {
        this.args = args == null ? new String[0] : args;
    }

    public String[] getArgs() {
        return args;
    }

    public void setData(byte[] data) {
        this.data = data == null ? new byte[0] : data;
    }

    public byte[] getData() {
        return data;
    }

    public String getURL() {
        return url;
    }

    public void setURL(String url) {
        this.url = url;
    }

    public String getType() {
        return type;
    }

    public void setType(String type) {
        this.type = type;
    }

    public String getAction() {
        return action;
    }

    public void setAction(String action) {
        this.action = action;
    }

    public String getID() {
        return id;
    }

    public void setID(String id) {
        this.id = id;
    }

    public boolean getResponseRequired() {
        return answered;
    }

    public void setResponseRequired(boolean responseRequired) {
        answered = responseRequired;
    }

    public void setCredentials(String username, char[] password) {
    }

    public int getStatus() {
        return INIT;   // (nothing ever takes one on)
    }

    public Invocation getPrevious() {
        return null;
    }

    public String getInvokingAuthority() {
        return null;
    }

    public String getInvokingID() {
        return null;
    }

    public String getInvokingAppName() {
        return null;
    }

    public String findType() throws IOException {
        if (type == null) {
            if (url == null) {
                throw new IllegalArgumentException();
            }
            throw new ContentHandlerException(url, ContentHandlerException.TYPE_UNKNOWN);
        }
        return type;
    }

    public Connection open(boolean timeouts) throws IOException {
        return Connector.open(url, Connector.READ, timeouts);
    }
}
