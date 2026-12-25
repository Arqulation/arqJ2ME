/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.io;

import java.io.IOException;
import java.util.Vector;
import javax.microedition.rms.RecordStore;
import javax.microedition.rms.RecordStoreException;

// The game's files: each is a record store whose name starts with FRONT, with the file in its one record
public class File {
    public static final int OUTSIDE_STORAGE_PATH = 0;
    public static final int INSIDE_STORAGE_PATH = 1;
    public static final String STORAGE_DRIVE = "a:";

    private static final String FRONT = "File ";

    private static final class Opened {
        String name;
        byte[] data;
        int length;
        int at;
        boolean changed;
    }

    private static final Vector OPEN = new Vector();

    public File() {
    }

    private static String storeOf(String name) {
        if (name == null || name.length() == 0 || name.length() > 27) {
            throw new IllegalArgumentException();
        }
        return FRONT + name;
    }

    private static byte[] load(String name) throws IOException {
        try {
            RecordStore s = RecordStore.openRecordStore(storeOf(name), false);
            byte[] data = s.getNumRecords() == 0 ? null : s.getRecord(1);
            s.closeRecordStore();
            return data == null ? new byte[0] : data;
        } catch (RecordStoreException e) {
            throw new IOException(name);
        }
    }

    private static void save(String name, byte[] data, int length) throws IOException {
        try {
            RecordStore s = RecordStore.openRecordStore(storeOf(name), true);
            if (s.getNumRecords() == 0) {
                s.addRecord(data, 0, length);
            } else {
                s.setRecord(1, data, 0, length);
            }
            s.closeRecordStore();
        } catch (RecordStoreException e) {
            throw new IOException(name);
        }
    }

    public static int checkFileName(String fileName) {
        return fileName.indexOf(':') >= 0 ? OUTSIDE_STORAGE_PATH : INSIDE_STORAGE_PATH;
    }

    public static int debugWrite(String fileName, String infoString) throws IOException {
        byte[] more = infoString.getBytes();
        byte[] old = exists(fileName) == 1 ? load(fileName) : new byte[0];
        byte[] all = new byte[old.length + more.length];
        System.arraycopy(old, 0, all, 0, old.length);
        System.arraycopy(more, 0, all, old.length, more.length);
        save(fileName, all, all.length);
        return 1;
    }

    public int open(String fileName) throws IOException {
        Opened f = new Opened();
        f.name = fileName;
        if (exists(fileName) != 1) {
            save(fileName, new byte[0], 0);
        }
        f.data = load(fileName);
        f.length = f.data.length;
        synchronized (OPEN) {
            int free = OPEN.indexOf(null);
            if (free < 0) {
                free = OPEN.size();
                OPEN.addElement(null);
            }
            OPEN.setElementAt(f, free);
            return free;
        }
    }

    private static Opened at(int descriptor) throws IOException {
        Object f = descriptor < 0 || descriptor >= OPEN.size() ? null : OPEN.elementAt(descriptor);
        if (f == null) {
            throw new IOException();
        }
        return (Opened) f;
    }

    // 1 when it's there, -1 when it isn't
    public static int exists(String fileName) {
        String store = storeOf(fileName);
        String[] all = RecordStore.listRecordStores();
        for (int i = 0; all != null && i < all.length; i++) {
            if (all[i].equals(store)) {
                return 1;
            }
        }
        return -1;
    }

    public int seek(int fileDescriptor, int seekpos) throws IOException {
        Opened f = at(fileDescriptor);
        if (seekpos < 0) {
            throw new IOException();
        }
        f.at = seekpos > f.length ? f.length : seekpos;
        return f.at;
    }

    public int length(int fileDescriptor) throws IOException {
        return at(fileDescriptor).length;
    }

    public int close(int fileDescriptor) throws IOException {
        Opened f = at(fileDescriptor);
        OPEN.setElementAt(null, fileDescriptor);
        if (f.changed) {
            save(f.name, f.data, f.length);
        }
        return 1;
    }

    public int write(int fileDescriptor, byte[] buf, int offset, int numBytes) throws IOException {
        Opened f = at(fileDescriptor);
        if (offset < 0 || numBytes < 0 || offset > buf.length - numBytes) {
            throw new IOException();
        }
        if (f.at + numBytes > f.data.length) {
            byte[] more = new byte[(f.at + numBytes) * 2];
            System.arraycopy(f.data, 0, more, 0, f.length);
            f.data = more;
        }
        System.arraycopy(buf, offset, f.data, f.at, numBytes);
        f.at += numBytes;
        f.length = f.at > f.length ? f.at : f.length;
        f.changed = true;
        return numBytes;
    }

    public int read(int fileDescriptor, byte[] buf, int offset, int numBytes) throws IOException {
        Opened f = at(fileDescriptor);
        if (offset < 0 || numBytes < 0 || offset > buf.length - numBytes) {
            throw new IOException();
        }
        int count = numBytes < f.length - f.at ? numBytes : f.length - f.at;
        System.arraycopy(f.data, f.at, buf, offset, count);
        f.at += count;
        return count;
    }

    public static int delete(String fileName) throws IOException {
        try {
            RecordStore.deleteRecordStore(storeOf(fileName));
        } catch (RecordStoreException e) {
            throw new IOException(fileName);
        }
        return 1;
    }

    public static int spaceAvailable() throws IOException {
        return 65536;
    }

    public static int rename(String source, String dest) throws IOException {
        copy(source, dest);
        return delete(source);
    }

    public static int copy(String source, String dest) throws IOException {
        byte[] data = load(source);
        save(dest, data, data.length);
        return 1;
    }

    public static boolean isDirectory(String pathName) {
        return pathName.length() == 0 || pathName.endsWith("/") || pathName.endsWith("\\");
    }

    public static String[] list(String pathName) {
        Vector found = new Vector();
        String[] all = RecordStore.listRecordStores();
        for (int i = 0; all != null && i < all.length; i++) {
            if (all[i].startsWith(FRONT)) {
                found.addElement(all[i].substring(FRONT.length()));
            }
        }
        String[] names = new String[found.size()];
        found.copyInto(names);
        return names;
    }

    public static String buildPath(String fileName) {
        return fileName;
    }

    public static void truncate(int fileDescriptor, int size) throws IOException {
        Opened f = at(fileDescriptor);
        f.length = size < 0 || size > f.length ? f.length : size;
        f.at = f.at > f.length ? f.length : f.at;
        f.changed = true;
    }
}
