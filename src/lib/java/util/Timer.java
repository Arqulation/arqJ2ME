/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.util;

// Its tasks run one after another on a thread of its own, which ends when it's cancelled
public class Timer {
    private final Vector tasks = new Vector();
    private boolean cancelled;
    private Thread thread;

    public Timer() {
        thread = new TimerThread(this);
        thread.start();
    }

    private void add(TimerTask task, long at, long period, boolean fixedRate) {
        if (at < 0 || period < 0) {
            throw new IllegalArgumentException();
        }
        synchronized (tasks) {
            if (cancelled || task.timer != null || task.cancelled) {
                throw new IllegalStateException();
            }
            task.timer = this;
            task.at = at;
            task.period = period;
            task.fixedRate = fixedRate;
            tasks.addElement(task);
            tasks.notify();
        }
    }

    private static long after(long delay) {
        if (delay < 0) {
            throw new IllegalArgumentException();
        }
        return System.currentTimeMillis() + delay;
    }

    private static long every(long period) {
        if (period <= 0) {
            throw new IllegalArgumentException();
        }
        return period;
    }

    public void schedule(TimerTask task, long delay) {
        add(task, after(delay), 0, false);
    }

    public void schedule(TimerTask task, Date time) {
        add(task, time.getTime(), 0, false);
    }

    public void schedule(TimerTask task, long delay, long period) {
        add(task, after(delay), every(period), false);
    }

    public void schedule(TimerTask task, Date first, long period) {
        add(task, first.getTime(), every(period), false);
    }

    public void scheduleAtFixedRate(TimerTask task, long delay, long period) {
        add(task, after(delay), every(period), true);
    }

    public void scheduleAtFixedRate(TimerTask task, Date first, long period) {
        add(task, first.getTime(), every(period), true);
    }

    public void cancel() {
        synchronized (tasks) {
            cancelled = true;
            tasks.removeAllElements();
            tasks.notify();
        }
    }

    void forget(TimerTask task) {
        synchronized (tasks) {
            tasks.removeElement(task);
        }
    }

    // The next task whose time has come, waited for; null when the timer's cancelled
    private TimerTask next() throws InterruptedException {
        synchronized (tasks) {
            while (!cancelled) {
                TimerTask first = null;
                for (int i = 0; i < tasks.size(); i++) {
                    TimerTask task = (TimerTask) tasks.elementAt(i);
                    if (first == null || task.at < first.at) {
                        first = task;
                    }
                }
                long now = System.currentTimeMillis();
                if (first == null) {
                    tasks.wait();
                } else if (first.at > now) {
                    tasks.wait(first.at - now);
                } else {
                    first.lastRun = first.at;
                    if (first.period > 0) {
                        first.at = first.fixedRate ? first.at + first.period : now + first.period;
                    } else {
                        tasks.removeElement(first);
                    }
                    return first;
                }
            }
            return null;
        }
    }

    void loop() {
        try {
            for (TimerTask task = next(); task != null; task = next()) {
                task.run();
            }
        } catch (InterruptedException e) {
            // (the thread's its own: it only ends)
        } finally {
            cancel();
        }
    }
}
