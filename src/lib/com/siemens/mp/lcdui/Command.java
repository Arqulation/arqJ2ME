/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

// (Not in Siemens' documents: a command with an icon for the middle key)
public class Command extends javax.microedition.lcdui.Command {
    public Command(String shortLabel, String longLabel, int type, int priority, char icon) {
        super(shortLabel, longLabel, type, priority);
    }

    public Command(String label, int type, int priority) {
        super(label, type, priority);
    }

    public Command(String label, int type, int priority, char icon) {
        super(label, type, priority);
    }
}
