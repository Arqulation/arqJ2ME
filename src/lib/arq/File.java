/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.IOException;
import java.io.InputStream;
import java.io.DataInputStream;
import javax.microedition.io.InputConnection;

// Connector's resource: names, a file in the game's .jar
public final class File implements InputConnection {
    private final byte[] data;

    public File(String name) throws IOException {
        data = Resource.whole(name.substring(name.indexOf(':') + 1));
    }

    public InputStream openInputStream() {
        return new java.io.ByteArrayInputStream(data);
    }

    public DataInputStream openDataInputStream() {
        return new DataInputStream(openInputStream());
    }

    public void close() {
    }
}
