/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.nokia.mid.ui;

// A buzz under the finger, which this phone hasn't got
public class TactileFeedback {
    public static final int FEEDBACK_STYLE_BASIC = 1, FEEDBACK_STYLE_SENSITIVE = 2;

    public boolean isTouchFeedbackSupported() {
        return false;
    }

    public void directFeedback(int style) {
        checkStyle(style);
    }

    public void registerFeedbackArea(Object on, int id, int x, int y, int width, int height, int style) {
        checkStyle(style);
    }

    public void unregisterFeedbackArea(Object on, int id) {
    }

    public void removeFeedbackForComponent(Object on) {
    }

    public void moveFeedbackAreaToFirstPriority(Object on, int id) {
    }

    private static void checkStyle(int style) {
        if (style != FEEDBACK_STYLE_BASIC && style != FEEDBACK_STYLE_SENSITIVE) {
            throw new IllegalArgumentException();
        }
    }
}
