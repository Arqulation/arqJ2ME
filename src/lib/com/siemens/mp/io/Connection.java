/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.io;

import java.io.IOException;

public class Connection {
    private ConnectionListener listener;

    public Connection(String connectTo) {
    }

    public void send(byte[] data) throws IOException {
        throw new IOException();
    }

    public void setListener(ConnectionListener listener) {
        this.listener = listener;
    }

    public ConnectionListener getListener() {
        return listener;
    }
}
