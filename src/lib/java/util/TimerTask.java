/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

public abstract class TimerTask implements Runnable {
    Timer timer;            // the one it's scheduled with
    long at;
    long period;            // 0 for once
    boolean fixedRate;
    boolean cancelled;
    long lastRun;

    protected TimerTask() {
    }

    public abstract void run();

    public boolean cancel() {
        Timer t = timer;
        boolean waiting = t != null && !cancelled && (period > 0 || lastRun == 0);
        cancelled = true;
        if (t != null) {
            t.forget(this);
        }
        return waiting;
    }

    public long scheduledExecutionTime() {
        return lastRun;
    }
}
