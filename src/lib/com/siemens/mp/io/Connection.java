/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.io;

import java.io.IOException;

public class Connection {
    private static ConnectionListener listener;

    public Connection(String connectTo) {
    }

    public void send(byte[] data) throws IOException {
        throw new IOException();
    }

    // (Both without an object, going by a game that calls the first so)
    public static void setListener(ConnectionListener listener) {
        Connection.listener = listener;
    }

    public static ConnectionListener getListener() {
        return listener;
    }
}
