/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

import javax.microedition.lcdui.Item;

// (Not in Siemens' documents: a form that can have an icon for the middle key)
public class Form extends javax.microedition.lcdui.Form {
    public Form(String title) {
        super(title);
    }

    public Form(String title, Item[] items) {
        super(title, items);
    }

    public void setCenterKeyIcon(char icon) {
    }
}
