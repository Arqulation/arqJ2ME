/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.samsung.util;

public class SM {
    private String to;
    private String from;
    private String text;

    public SM() {
    }

    public SM(String dest, String callback, String textMessage) {
        to = dest;
        from = callback;
        text = textMessage;
    }

    public void setDestAddress(String address) {
        to = address;
    }

    public void setCallbackAddress(String address) {
        from = address;
    }

    public void setData(String textMessage) {
        text = textMessage;
    }

    public String getDestAddress() {
        return to;
    }

    public String getCallbackAddress() {
        return from;
    }

    public String getData() {
        return text;
    }
}
