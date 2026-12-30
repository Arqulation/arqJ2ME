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

    // (Some games call these with an object, others without: see resolveMethod in src/vm/interpret.c)
    public void setListener(ConnectionListener listener) {
        Connection.listener = listener;
    }

    public static void setListener$other(ConnectionListener listener) {
        Connection.listener = listener;
    }

    public ConnectionListener getListener() {
        return listener;
    }

    public static ConnectionListener getListener$other() {
        return listener;
    }
}
