/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.xml.namespace;

public class QName {
    private final String space, local, prefix;

    public QName(String local) {
        this("", local);
    }

    public QName(String space, String local) {
        this(space, local, "");
    }

    public QName(String space, String local, String prefix) {
        if (local == null || prefix == null) {
            throw new IllegalArgumentException();
        }
        this.space = space == null ? "" : space;
        this.local = local;
        this.prefix = prefix;
    }

    public String getNamespaceURI() {
        return space;
    }

    public String getLocalPart() {
        return local;
    }

    public String getPrefix() {
        return prefix;
    }

    public final boolean equals(Object other) {
        return other instanceof QName && ((QName) other).space.equals(space) && ((QName) other).local.equals(local);
    }

    public final int hashCode() {
        return space.hashCode() ^ local.hashCode();
    }

    public String toString() {
        return space.length() == 0 ? local : "{" + space + "}" + local;
    }

    public static QName valueOf(String text) {
        int end = text.indexOf('}');
        if (!text.startsWith("{")) {
            return new QName(text);
        }
        if (end < 0) {
            throw new IllegalArgumentException(text);
        }
        return new QName(text.substring(1, end), text.substring(end + 1));
    }
}
