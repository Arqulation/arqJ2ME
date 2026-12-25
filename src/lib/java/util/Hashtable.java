/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

// Buckets from 11, twice as many and one more when it's three quarters full, each a list with the newest
// first. A game that goes through one sees that order, so it's the usual one.
public class Hashtable {
    HashtableEntry[] table;
    int count;

    public Hashtable() {
        this(11);
    }

    public Hashtable(int capacity) {
        if (capacity < 0) {
            throw new IllegalArgumentException();
        }
        table = new HashtableEntry[capacity == 0 ? 1 : capacity];
    }

    public int size() {
        return count;
    }

    public boolean isEmpty() {
        return count == 0;
    }

    public synchronized Enumeration keys() {
        return new HashtableElements(this, true);
    }

    public synchronized Enumeration elements() {
        return new HashtableElements(this, false);
    }

    private HashtableEntry find(Object key) {
        int hash = key.hashCode();
        for (HashtableEntry e = table[(hash & 0x7fffffff) % table.length]; e != null; e = e.next) {
            if (e.hash == hash && e.key.equals(key)) {
                return e;
            }
        }
        return null;
    }

    public synchronized boolean contains(Object value) {
        if (value == null) {
            throw new NullPointerException();
        }
        for (int i = table.length - 1; i >= 0; i--) {
            for (HashtableEntry e = table[i]; e != null; e = e.next) {
                if (e.value.equals(value)) {
                    return true;
                }
            }
        }
        return false;
    }

    public synchronized boolean containsKey(Object key) {
        return find(key) != null;
    }

    public synchronized Object get(Object key) {
        HashtableEntry e = find(key);
        return e == null ? null : e.value;
    }

    protected void rehash() {
        HashtableEntry[] old = table;
        HashtableEntry[] more = new HashtableEntry[old.length * 2 + 1];
        for (int i = old.length - 1; i >= 0; i--) {
            for (HashtableEntry e = old[i]; e != null;) {
                HashtableEntry next = e.next;
                int at = (e.hash & 0x7fffffff) % more.length;
                e.next = more[at];
                more[at] = e;
                e = next;
            }
        }
        table = more;
    }

    public synchronized Object put(Object key, Object value) {
        if (value == null) {
            throw new NullPointerException();
        }
        HashtableEntry e = find(key);
        if (e != null) {
            Object old = e.value;
            e.value = value;
            return old;
        }
        if (count >= table.length * 3 / 4) {
            rehash();
        }
        e = new HashtableEntry();
        e.hash = key.hashCode();
        e.key = key;
        e.value = value;
        int at = (e.hash & 0x7fffffff) % table.length;
        e.next = table[at];
        table[at] = e;
        count++;
        return null;
    }

    public synchronized Object remove(Object key) {
        int hash = key.hashCode();
        int at = (hash & 0x7fffffff) % table.length;
        HashtableEntry before = null;
        for (HashtableEntry e = table[at]; e != null; before = e, e = e.next) {
            if (e.hash == hash && e.key.equals(key)) {
                if (before == null) {
                    table[at] = e.next;
                } else {
                    before.next = e.next;
                }
                count--;
                return e.value;
            }
        }
        return null;
    }

    public synchronized void clear() {
        for (int i = 0; i < table.length; i++) {
            table[i] = null;
        }
        count = 0;
    }

    public synchronized String toString() {
        StringBuffer text = new StringBuffer("{");
        for (Enumeration e = keys(); e.hasMoreElements();) {
            Object key = e.nextElement();
            text.append(key).append("=").append(get(key));
            if (e.hasMoreElements()) {
                text.append(", ");
            }
        }
        return text.append("}").toString();
    }
}
