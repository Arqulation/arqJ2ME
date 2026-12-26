/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.io.file;

import java.util.Enumeration;
import java.util.Vector;

// The phone has no memory for files, so there's never a root, and Connector opens no file: address
public class FileSystemRegistry {
    private FileSystemRegistry() {
    }

    public static boolean addFileSystemListener(FileSystemListener listener) {
        if (listener == null) {
            throw new NullPointerException();
        }
        return false;
    }

    public static boolean removeFileSystemListener(FileSystemListener listener) {
        if (listener == null) {
            throw new NullPointerException();
        }
        return false;
    }

    public static Enumeration listRoots() {
        return new Vector().elements();
    }
}
