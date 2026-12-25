/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.lang;

public class Thread implements Runnable {
    public static final int MIN_PRIORITY = 1;
    public static final int NORM_PRIORITY = 5;
    public static final int MAX_PRIORITY = 10;

    private static int made;

    private int slot;       // the machine's thread, from 1; 0 before it starts, -1 when it's over
    private int priority = NORM_PRIORITY;
    private Runnable target;
    private String name;

    public Thread() {
        this(null, null);
    }

    public Thread(Runnable target) {
        this(target, null);
    }

    public Thread(String name) {
        this(null, name);
    }

    public Thread(Runnable target, String name) {
        this.target = target;
        this.name = name == null ? "Thread-" + made++ : name;
        Thread by = currentThread();
        if (by != null && by.priority != 0) {
            priority = by.priority;
        }
    }

    public static native Thread currentThread();

    public static native void yield();

    public static native void sleep(long ms) throws InterruptedException;

    public static native int activeCount();

    public native void start();

    public native void interrupt();

    public final native boolean isAlive();

    private native void changed();

    // What the machine starts
    private void enter() {
        run();
    }

    public void run() {
        if (target != null) {
            target.run();
        }
    }

    public final void setPriority(int priority) {
        if (priority < MIN_PRIORITY || priority > MAX_PRIORITY) {
            throw new IllegalArgumentException();
        }
        this.priority = priority;
        changed();
    }

    public final int getPriority() {
        return priority;
    }

    public final String getName() {
        return name == null ? "main" : name;
    }

    public final void join() throws InterruptedException {
        synchronized (this) {
            while (isAlive()) {
                wait();
            }
        }
    }

    public String toString() {
        return "Thread[" + getName() + "," + priority + "]";
    }
}
