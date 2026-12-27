/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.xml.rpc;

import javax.xml.namespace.QName;

public class Element extends Type {
    public static final int UNBOUNDED = -1;

    public final QName name;
    public final Type contentType;
    public final boolean isNillable, isArray, isOptional;
    public final int minOccurs, maxOccurs;

    public Element(QName name, Type type) {
        this(name, type, 1, 1, false);
    }

    public Element(QName name, Type type, int minOccurs, int maxOccurs, boolean nillable) {
        super(9);
        if (name == null || type == null || type instanceof Element || minOccurs < 0
            || (maxOccurs != UNBOUNDED && (maxOccurs < 1 || minOccurs > maxOccurs))) {
            throw new IllegalArgumentException();
        }
        this.name = name;
        this.contentType = type;
        this.minOccurs = minOccurs;
        this.maxOccurs = maxOccurs;
        isNillable = nillable;
        isArray = maxOccurs > 1 || maxOccurs == UNBOUNDED;
        isOptional = minOccurs == 0;
    }
}
