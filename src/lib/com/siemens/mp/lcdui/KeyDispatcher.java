/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.lcdui;

// (Not in Siemens' documents: worked out from two games)
public interface KeyDispatcher {
    // A key went down in the form: true when that's all it should do
    boolean keyEvent(int code);
}
