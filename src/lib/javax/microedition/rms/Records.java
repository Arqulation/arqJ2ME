/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.rms;

// RecordStore.enumerateRecords'
final class Records implements RecordEnumeration, RecordListener {
    private RecordStore store;
    private final RecordFilter filter;
    private final RecordComparator order;
    private boolean kept;
    private int[] ids = new int[0];
    private int count;
    private int at;           // the next one

    Records(RecordStore store, RecordFilter filter, RecordComparator order, boolean kept) {
        this.store = store;
        this.filter = filter;
        this.order = order;
        keepUpdated(kept);
        rebuild();
    }

    private void check() {
        if (store == null) {
            throw new IllegalStateException();
        }
    }

    private static byte[] read(RecordStore store, int id) throws RecordStoreException {
        byte[] data = store.getRecord(id);
        return data == null ? new byte[0] : data;
    }

    public synchronized void rebuild() {
        check();
        int[] all = store.ids();
        ids = new int[all.length];
        count = 0;
        at = 0;
        try {
            byte[][] data = new byte[all.length][];
            for (int i = 0; i < all.length; i++) {
                byte[] record = filter == null && order == null ? null : read(store, all[i]);
                if (filter != null && !filter.matches(record)) {
                    continue;
                }
                int to = count++;
                while (order != null && to > 0 && order.compare(data[to - 1], record) == RecordComparator.FOLLOWS) {
                    data[to] = data[to - 1];
                    ids[to] = ids[to - 1];
                    to--;
                }
                data[to] = record;
                ids[to] = all[i];
            }
        } catch (RecordStoreException e) {
            count = 0;
        }
    }

    public int numRecords() {
        check();
        return count;
    }

    public synchronized int nextRecordId() throws InvalidRecordIDException {
        check();
        if (at >= count) {
            throw new InvalidRecordIDException();
        }
        return ids[at++];
    }

    public synchronized int previousRecordId() throws InvalidRecordIDException {
        check();
        if (count == 0 || at == 1) {
            throw new InvalidRecordIDException();
        }
        // (Before the first is the last: it goes around from where it starts)
        at = at == 0 ? count : at - 1;
        return ids[at - 1];
    }

    public byte[] nextRecord() throws InvalidRecordIDException, RecordStoreNotOpenException, RecordStoreException {
        check();
        if (!store.isOpen()) {
            throw new RecordStoreNotOpenException();
        }
        return store.getRecord(nextRecordId());
    }

    public byte[] previousRecord() throws InvalidRecordIDException, RecordStoreNotOpenException, RecordStoreException {
        check();
        if (!store.isOpen()) {
            throw new RecordStoreNotOpenException();
        }
        return store.getRecord(previousRecordId());
    }

    public boolean hasNextElement() {
        check();
        return at < count;
    }

    public boolean hasPreviousElement() {
        check();
        return count > 0 && at != 1;
    }

    public void reset() {
        check();
        at = 0;
    }

    public void keepUpdated(boolean keep) {
        check();
        if (keep != kept) {
            kept = keep;
            if (keep) {
                store.addRecordListener(this);
                rebuild();
            } else {
                store.removeRecordListener(this);
            }
        }
    }

    public boolean isKeptUpdated() {
        check();
        return kept;
    }

    public void destroy() {
        check();
        store.removeRecordListener(this);
        store = null;
    }

    private void changed() {
        if (store != null) {
            int was = at;
            rebuild();
            at = was < count ? was : count;
        }
    }

    public void recordAdded(RecordStore store, int id) {
        changed();
    }

    public void recordChanged(RecordStore store, int id) {
        changed();
    }

    public void recordDeleted(RecordStore store, int id) {
        changed();
    }
}
