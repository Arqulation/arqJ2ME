/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

import java.util.Enumeration;
import java.util.Vector;

public class DataElement {
    public static final int NULL = 0;
    public static final int U_INT_1 = 8;
    public static final int U_INT_2 = 9;
    public static final int U_INT_4 = 10;
    public static final int U_INT_8 = 11;
    public static final int U_INT_16 = 12;
    public static final int INT_1 = 16;
    public static final int INT_2 = 17;
    public static final int INT_4 = 18;
    public static final int INT_8 = 19;
    public static final int INT_16 = 20;
    public static final int URL = 64;
    public static final int UUID = 24;
    public static final int BOOL = 40;
    public static final int STRING = 32;
    public static final int DATSEQ = 48;
    public static final int DATALT = 56;

    private final int type;
    private final long number;
    private final Object value;

    public DataElement(int valueType) {
        type = valueType;
        number = 0;
        value = valueType == DATSEQ || valueType == DATALT ? new Vector() : null;
    }

    public DataElement(boolean bool) {
        type = BOOL;
        number = bool ? 1 : 0;
        value = null;
    }

    public DataElement(int valueType, long value) {
        type = valueType;
        number = value;
        this.value = null;
    }

    public DataElement(int valueType, Object value) {
        type = valueType;
        number = 0;
        this.value = value;
    }

    private Vector parts() {
        if (type != DATSEQ && type != DATALT) {
            throw new ClassCastException();
        }
        return (Vector) value;
    }

    public void addElement(DataElement elem) {
        parts().addElement(elem);
    }

    public void insertElementAt(DataElement elem, int index) {
        parts().insertElementAt(elem, index);
    }

    public int getSize() {
        return parts().size();
    }

    public boolean removeElement(DataElement elem) {
        return parts().removeElement(elem);
    }

    public int getDataType() {
        return type;
    }

    public long getLong() {
        return number;
    }

    public boolean getBoolean() {
        if (type != BOOL) {
            throw new ClassCastException();
        }
        return number != 0;
    }

    public Object getValue() {
        if (type == DATSEQ || type == DATALT) {
            Enumeration all = parts().elements();
            return all;
        }
        return value;
    }
}
