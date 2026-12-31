/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

import arq.Phone;
import arq.Resource;
import java.io.DataInputStream;
import java.io.InputStream;

public final class Class {
    private int type;       // the machine's number for it (vm.h)

    private Class() {
    }

    public static native Class forName(String name) throws ClassNotFoundException;

    public native Object newInstance() throws InstantiationException, IllegalAccessException;

    public native String getName();

    public native boolean isInstance(Object o);

    public native boolean isAssignableFrom(Class c);

    public native boolean isInterface();

    public boolean isArray() {
        return type >> 16 != 0;
    }

    // A name with no slash in front is beside the class
    public InputStream getResourceAsStream(String name) {
        if (name.startsWith("/")) {
            name = name.substring(1);
        } else {
            String of = getName();
            int dot = of.lastIndexOf('.');
            if (dot >= 0) {
                name = of.substring(0, dot + 1).replace('.', '/') + name;
            }
        }
        InputStream in = Resource.open(name);
        return in != null && Phone.layout() == Phone.SIEMENS ? new DataInputStream(in) : in;    // what their games cast it to
    }

    public String toString() {
        return (isInterface() ? "interface " : "class ") + getName();
    }
}
