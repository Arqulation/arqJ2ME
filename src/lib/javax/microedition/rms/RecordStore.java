/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.rms;

import java.util.Vector;

public class RecordStore {
    public static final int AUTHMODE_PRIVATE = 0;
    public static final int AUTHMODE_ANY = 1;

    private static final Vector OPEN = new Vector();

    private final String name;
    private int opened;          // how many times, less the closes
    private final Vector listeners = new Vector();

    private RecordStore(String name) {
        this.name = name;
    }

    // --- All of them

    public static RecordStore openRecordStore(String name, boolean create) throws RecordStoreException {
        if (name.length() < 1 || name.length() > 32) {
            throw new IllegalArgumentException();
        }
        synchronized (OPEN) {
            for (int i = 0; i < OPEN.size(); i++) {
                RecordStore store = (RecordStore) OPEN.elementAt(i);
                if (store.name.equals(name)) {
                    store.opened++;
                    return store;
                }
            }
            int there = Stores.open(name, create);
            if (there == 0) {
                throw new RecordStoreNotFoundException(name);
            }
            if (there < 0) {
                throw new RecordStoreFullException(name);
            }
            RecordStore store = new RecordStore(name);
            store.opened = 1;
            OPEN.addElement(store);
            return store;
        }
    }

    public static RecordStore openRecordStore(String name, boolean create, int mode, boolean writable) throws RecordStoreException {
        return openRecordStore(name, create);
    }

    // Another game's: there's only this one
    public static RecordStore openRecordStore(String name, String vendor, String suite) throws RecordStoreException {
        return openRecordStore(name, false);
    }

    public static void deleteRecordStore(String name) throws RecordStoreException {
        synchronized (OPEN) {
            for (int i = 0; i < OPEN.size(); i++) {
                if (((RecordStore) OPEN.elementAt(i)).name.equals(name)) {
                    throw new RecordStoreException(name + " is open");
                }
            }
            if (!Stores.delete(name)) {
                throw new RecordStoreNotFoundException(name);
            }
        }
    }

    public static String[] listRecordStores() {
        Vector names = new Vector();
        for (String name = Stores.name(0); name != null; name = Stores.name(names.size())) {
            names.addElement(name);
        }
        if (names.isEmpty()) {
            return null;
        }
        String[] all = new String[names.size()];
        names.copyInto(all);
        return all;
    }

    // --- One

    private void check() throws RecordStoreNotOpenException {
        if (opened <= 0) {
            throw new RecordStoreNotOpenException(name);
        }
    }

    public void closeRecordStore() throws RecordStoreNotOpenException, RecordStoreException {
        synchronized (OPEN) {
            check();
            if (--opened == 0) {
                OPEN.removeElement(this);
                listeners.removeAllElements();
            }
        }
    }

    boolean isOpen() {
        return opened > 0;
    }

    public void setMode(int mode, boolean writable) throws RecordStoreException {
        if (mode != AUTHMODE_PRIVATE && mode != AUTHMODE_ANY) {
            throw new IllegalArgumentException();
        }
    }

    public String getName() throws RecordStoreNotOpenException {
        check();
        return name;
    }

    public int getVersion() throws RecordStoreNotOpenException {
        check();
        return Stores.about(name, Stores.VERSION);
    }

    public int getNumRecords() throws RecordStoreNotOpenException {
        check();
        return Stores.about(name, Stores.COUNT);
    }

    public int getSize() throws RecordStoreNotOpenException {
        check();
        return Stores.about(name, Stores.SIZE);
    }

    public int getSizeAvailable() throws RecordStoreNotOpenException {
        check();
        return Stores.about(name, Stores.FREE);
    }

    public long getLastModified() throws RecordStoreNotOpenException {
        check();
        return Stores.time(name);
    }

    public int getNextRecordID() throws RecordStoreNotOpenException, RecordStoreException {
        check();
        return Stores.about(name, Stores.NEXT);
    }

    public void addRecordListener(RecordListener l) {
        if (!listeners.contains(l)) {
            listeners.addElement(l);
        }
    }

    public void removeRecordListener(RecordListener l) {
        listeners.removeElement(l);
    }

    // 0 for added, 1 changed, 2 deleted
    private void tell(int what, int id) {
        for (int i = 0; i < listeners.size(); i++) {
            RecordListener l = (RecordListener) listeners.elementAt(i);
            if (what == 0) {
                l.recordAdded(this, id);
            } else if (what == 1) {
                l.recordChanged(this, id);
            } else {
                l.recordDeleted(this, id);
            }
        }
    }

    private int write(int id, byte[] data, int from, int count) throws RecordStoreException {
        check();
        if (data == null ? count != 0 : from < 0 || count < 0 || from > data.length - count) {
            if (data == null) {
                throw new NullPointerException();
            }
            throw new ArrayIndexOutOfBoundsException();
        }
        int done = Stores.write(name, id, data, from, count);
        if (done < 0) {
            throw new RecordStoreFullException(name);
        }
        if (done == 0) {
            throw new InvalidRecordIDException(name + " " + id);
        }
        return done;
    }

    public int addRecord(byte[] data, int from, int count) throws RecordStoreNotOpenException, RecordStoreException, RecordStoreFullException {
        int id = write(0, data, from, count);
        tell(0, id);
        return id;
    }

    public void setRecord(int id, byte[] data, int from, int count)
            throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException, RecordStoreFullException {
        if (id <= 0) {
            check();
            throw new InvalidRecordIDException(name + " " + id);
        }
        write(id, data, from, count);
        tell(1, id);
    }

    public void deleteRecord(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        if (!Stores.remove(name, id)) {
            throw new InvalidRecordIDException(name + " " + id);
        }
        tell(2, id);
    }

    public int getRecordSize(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        check();
        int size = Stores.size(name, id);
        if (size < 0) {
            throw new InvalidRecordIDException(name + " " + id);
        }
        return size;
    }

    public int getRecord(int id, byte[] into, int at) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        int size = getRecordSize(id);
        if (at < 0 || at > into.length - size) {
            throw new ArrayIndexOutOfBoundsException();
        }
        Stores.read(name, id, into, at);
        return size;
    }

    // null when it's empty
    public byte[] getRecord(int id) throws RecordStoreNotOpenException, InvalidRecordIDException, RecordStoreException {
        int size = getRecordSize(id);
        if (size == 0) {
            return null;
        }
        byte[] data = new byte[size];
        Stores.read(name, id, data, 0);
        return data;
    }

    int[] ids() {
        return Stores.ids(name);
    }

    public RecordEnumeration enumerateRecords(RecordFilter filter, RecordComparator order, boolean keepUpdated) throws RecordStoreNotOpenException {
        check();
        return new Records(this, filter, order, keepUpdated);
    }
}
