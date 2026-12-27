/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.io;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

// The phone has no signal: whatever needs one fails at once
public class Connector {
    public static final int READ = 1;
    public static final int WRITE = 2;
    public static final int READ_WRITE = 3;

    private Connector() {
    }

    public static Connection open(String name) throws IOException {
        return open(name, READ_WRITE);
    }

    public static Connection open(String name, int mode) throws IOException {
        return open(name, mode, false);
    }

    public static Connection open(String name, int mode, boolean timeouts) throws IOException {
        if (name == null || mode < READ || mode > READ_WRITE) {
            throw new IllegalArgumentException();
        }
        if (name.startsWith("resource:")) {
            return new arq.File(name);
        }
        if (name.startsWith("file:")) {
            return new arq.Storage(name, mode);
        }
        if (name.startsWith("sensor:")) {
            return new arq.TiltConnection(name);
        }
        if (name.startsWith("sms://") || name.startsWith("cbs://")) {
            return new arq.Messages(name);
        }
        throw new ConnectionNotFoundException(name);
    }

    public static InputStream openInputStream(String name) throws IOException {
        return openDataInputStream(name);
    }

    public static DataInputStream openDataInputStream(String name) throws IOException {
        Connection c = open(name, READ);
        if (!(c instanceof InputConnection)) {
            throw new IllegalArgumentException();
        }
        return ((InputConnection) c).openDataInputStream();
    }

    public static OutputStream openOutputStream(String name) throws IOException {
        Connection c = open(name, WRITE);
        if (!(c instanceof OutputConnection)) {
            throw new IllegalArgumentException();
        }
        return ((OutputConnection) c).openOutputStream();
    }

    public static DataOutputStream openDataOutputStream(String name) throws IOException {
        Connection c = open(name, WRITE);
        if (!(c instanceof OutputConnection)) {
            throw new IllegalArgumentException();
        }
        return ((OutputConnection) c).openDataOutputStream();
    }
}
