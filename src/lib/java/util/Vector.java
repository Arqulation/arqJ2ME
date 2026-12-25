/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public class Vector {
    protected Object[] elementData;
    protected int elementCount;
    protected int capacityIncrement;

    public Vector() {
        this(10, 0);
    }

    public Vector(int capacity) {
        this(capacity, 0);
    }

    public Vector(int capacity, int increment) {
        if (capacity < 0) {
            throw new IllegalArgumentException();
        }
        elementData = new Object[capacity];
        capacityIncrement = increment;
    }

    private void check(int index) {
        if (index < 0 || index >= elementCount) {
            throw new ArrayIndexOutOfBoundsException(index);
        }
    }

    public synchronized void copyInto(Object[] into) {
        System.arraycopy(elementData, 0, into, 0, elementCount);
    }

    public synchronized void trimToSize() {
        resize(elementCount);
    }

    private void resize(int capacity) {
        if (capacity != elementData.length) {
            Object[] data = new Object[capacity];
            System.arraycopy(elementData, 0, data, 0, elementCount);
            elementData = data;
        }
    }

    public synchronized void ensureCapacity(int least) {
        if (least > elementData.length) {
            int more = capacityIncrement > 0 ? elementData.length + capacityIncrement : elementData.length * 2;
            resize(more < least ? least : more);
        }
    }

    public synchronized void setSize(int size) {
        if (size < 0) {
            throw new ArrayIndexOutOfBoundsException(size);
        }
        ensureCapacity(size);
        for (int i = size; i < elementCount; i++) {
            elementData[i] = null;
        }
        elementCount = size;
    }

    public int capacity() {
        return elementData.length;
    }

    public int size() {
        return elementCount;
    }

    public boolean isEmpty() {
        return elementCount == 0;
    }

    public synchronized Enumeration elements() {
        return new VectorElements(this);
    }

    public boolean contains(Object o) {
        return indexOf(o, 0) >= 0;
    }

    public int indexOf(Object o) {
        return indexOf(o, 0);
    }

    public synchronized int indexOf(Object o, int from) {
        for (int i = from; i < elementCount; i++) {
            if (o == null ? elementData[i] == null : o.equals(elementData[i])) {
                return i;
            }
        }
        return -1;
    }

    public int lastIndexOf(Object o) {
        return lastIndexOf(o, elementCount - 1);
    }

    public synchronized int lastIndexOf(Object o, int from) {
        if (from >= elementCount) {
            throw new IndexOutOfBoundsException();
        }
        for (int i = from; i >= 0; i--) {
            if (o == null ? elementData[i] == null : o.equals(elementData[i])) {
                return i;
            }
        }
        return -1;
    }

    public synchronized Object elementAt(int index) {
        check(index);
        return elementData[index];
    }

    public synchronized Object firstElement() {
        if (elementCount == 0) {
            throw new NoSuchElementException();
        }
        return elementData[0];
    }

    public synchronized Object lastElement() {
        if (elementCount == 0) {
            throw new NoSuchElementException();
        }
        return elementData[elementCount - 1];
    }

    public synchronized void setElementAt(Object o, int index) {
        check(index);
        elementData[index] = o;
    }

    public synchronized void removeElementAt(int index) {
        check(index);
        System.arraycopy(elementData, index + 1, elementData, index, elementCount - index - 1);
        elementData[--elementCount] = null;
    }

    public synchronized void insertElementAt(Object o, int index) {
        if (index < 0 || index > elementCount) {
            throw new ArrayIndexOutOfBoundsException(index);
        }
        ensureCapacity(elementCount + 1);
        System.arraycopy(elementData, index, elementData, index + 1, elementCount - index);
        elementData[index] = o;
        elementCount++;
    }

    public synchronized void addElement(Object o) {
        ensureCapacity(elementCount + 1);
        elementData[elementCount++] = o;
    }

    public synchronized boolean removeElement(Object o) {
        int index = indexOf(o, 0);
        if (index < 0) {
            return false;
        }
        removeElementAt(index);
        return true;
    }

    public synchronized void removeAllElements() {
        for (int i = 0; i < elementCount; i++) {
            elementData[i] = null;
        }
        elementCount = 0;
    }

    public synchronized String toString() {
        StringBuffer text = new StringBuffer("[");
        for (int i = 0; i < elementCount; i++) {
            if (i > 0) {
                text.append(", ");
            }
            text.append(elementData[i]);
        }
        return text.append("]").toString();
    }
}
