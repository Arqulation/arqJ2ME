/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

final class VectorElements implements Enumeration {
    private final Vector of;
    private int at;

    VectorElements(Vector of) {
        this.of = of;
    }

    public boolean hasMoreElements() {
        return at < of.elementCount;
    }

    public Object nextElement() {
        synchronized (of) {
            if (at >= of.elementCount) {
                throw new NoSuchElementException();
            }
            return of.elementData[at++];
        }
    }
}
