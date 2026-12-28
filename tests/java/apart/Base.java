/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package apart;

/** Has a method that only its own package sees: a class elsewhere with one of the same name doesn't replace it */
public class Base {
    String name() {
        return "the package's own";
    }

    protected String open() {
        return "Base's";
    }

    public final String both() {
        return name() + ", " + open();
    }
}
