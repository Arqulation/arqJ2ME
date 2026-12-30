/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

import arq.KeyTaker;
import javax.microedition.lcdui.Item;

// (Not in Siemens' documents: a form that can have an icon for the middle key)
public class Form extends javax.microedition.lcdui.Form implements KeyTaker {
    private KeyDispatcher dispatcher;

    public Form(String title) {
        super(title);
    }

    public Form(String title, Item[] items) {
        super(title, items);
    }

    public void setKeyDispatcher(KeyDispatcher dispatcher) {
        this.dispatcher = dispatcher;
    }

    public boolean takes(int code) {
        return dispatcher != null && dispatcher.keyEvent(code);
    }

    public void setCenterKeyIcon(char icon) {
    }
}
