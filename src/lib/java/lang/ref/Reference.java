/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang.ref;

public abstract class Reference {
    private Object referent;    // (the collector doesn't follow a weak one's)

    Reference(Object referent) {
        this.referent = referent;
    }

    public Object get() {
        return referent;
    }

    public void clear() {
        referent = null;
    }
}
