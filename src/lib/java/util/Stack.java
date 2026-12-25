/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public class Stack extends Vector {
    public Stack() {
    }

    public Object push(Object o) {
        addElement(o);
        return o;
    }

    public synchronized Object pop() {
        Object o = peek();
        removeElementAt(elementCount - 1);
        return o;
    }

    public synchronized Object peek() {
        if (elementCount == 0) {
            throw new EmptyStackException();
        }
        return elementData[elementCount - 1];
    }

    public boolean empty() {
        return elementCount == 0;
    }

    public synchronized int search(Object o) {
        int index = lastIndexOf(o);
        return index < 0 ? -1 : elementCount - index;
    }
}
