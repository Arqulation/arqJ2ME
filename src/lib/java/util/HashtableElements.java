/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

final class HashtableElements implements Enumeration {
    private final HashtableEntry[] table;
    private final boolean keys;
    private int at;
    private HashtableEntry entry;

    HashtableElements(Hashtable of, boolean keys) {
        table = of.table;
        at = table.length;
        this.keys = keys;
    }

    public boolean hasMoreElements() {
        while (entry == null && at > 0) {
            entry = table[--at];
        }
        return entry != null;
    }

    public Object nextElement() {
        if (!hasMoreElements()) {
            throw new NoSuchElementException();
        }
        HashtableEntry e = entry;
        entry = e.next;
        return keys ? e.key : e.value;
    }
}
