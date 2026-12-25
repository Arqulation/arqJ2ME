/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

final class TimerThread extends Thread {
    private final Timer timer;

    TimerThread(Timer timer) {
        this.timer = timer;
    }

    public void run() {
        timer.loop();
    }
}
