/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

import java.util.*;

// Threads, locks and time. What it prints doesn't depend on how the threads take turns.
public class Threads {
    static int counter;
    static final Object lock = new Object();
    static boolean ready;

    static synchronized void count(int n) {
        for (int i = 0; i < n; i++) {
            int v = counter;
            if ((i & 63) == 0) {
                Thread.yield();
            }
            counter = v + 1;
        }
    }

    static class Queue {
        private final Vector items = new Vector();

        synchronized void put(Object o) throws InterruptedException {
            while (items.size() >= 3) {
                wait();
            }
            items.addElement(o);
            notifyAll();
        }

        synchronized Object take() throws InterruptedException {
            while (items.isEmpty()) {
                wait();
            }
            Object o = items.elementAt(0);
            items.removeElementAt(0);
            notifyAll();
            return o;
        }
    }

    static int nested(int n) {
        synchronized (lock) {
            return n == 0 ? 0 : 1 + nested(n - 1);
        }
    }

    public static void main(String[] args) throws Exception {
        Thread[] threads = new Thread[8];
        for (int i = 0; i < threads.length; i++) {
            threads[i] = new Thread() {
                public void run() {
                    for (int k = 0; k < 20; k++) {
                        count(100);
                    }
                }
            };
        }
        for (int i = 0; i < threads.length; i++) {
            threads[i].start();
        }
        for (int i = 0; i < threads.length; i++) {
            threads[i].join();
        }
        System.out.println(counter + " " + threads[0].isAlive());

        final Queue queue = new Queue();
        final int[] sum = new int[1];
        Thread taker = new Thread(new Runnable() {
            public void run() {
                try {
                    for (Object o = queue.take(); !o.equals("end"); o = queue.take()) {
                        sum[0] = sum[0] * 31 + ((Integer) o).intValue();
                    }
                } catch (InterruptedException e) {
                    System.out.println("interrupted?");
                }
            }
        }, "taker");
        taker.start();
        for (int i = 0; i < 500; i++) {
            queue.put(new Integer(i));
        }
        queue.put("end");
        taker.join();
        System.out.println(sum[0] + " " + taker.getName());

        long before = System.currentTimeMillis();
        Thread.sleep(120);
        long slept = System.currentTimeMillis() - before;
        System.out.println(slept >= 119 && slept < 200);
        synchronized (lock) {
            before = System.currentTimeMillis();
            lock.wait(50);
            slept = System.currentTimeMillis() - before;
            System.out.println(slept >= 49 && slept < 120);
            System.out.println(nested(100));
        }

        Thread sleeper = new Thread() {
            public void run() {
                try {
                    Thread.sleep(100000);
                    System.out.println("slept");
                } catch (InterruptedException e) {
                    System.out.println("woken");
                }
                synchronized (lock) {
                    try {
                        lock.wait();
                    } catch (InterruptedException e) {
                        System.out.println("woken from wait " + nested(3));
                    }
                }
            }
        };
        sleeper.start();
        Thread.sleep(30);
        sleeper.interrupt();
        Thread.sleep(30);
        sleeper.interrupt();
        sleeper.join();
        try {
            sleeper.start();
        } catch (IllegalThreadStateException e) {
            System.out.println("only once");
        }

        final int[] ticks = new int[2];
        Timer timer = new Timer();
        timer.schedule(new TimerTask() {
            public void run() {
                if (++ticks[0] == 5) {
                    cancel();
                }
            }
        }, 10, 10);
        timer.schedule(new TimerTask() {
            public void run() {
                ticks[1] = ticks[0];
            }
        }, 150);
        Thread.sleep(300);
        timer.cancel();
        System.out.println(ticks[0] + " " + ticks[1]);

        // One starts another class's initializer while this one waits for it
        Thread first = new Thread() {
            public void run() {
                System.out.println(Slow.value);
            }
        };
        first.start();
        Thread.sleep(10);
        System.out.println(Slow.value);
        first.join();

        // One that lets go of a lock and takes it again at once doesn't keep another out
        final Object door = new Object();
        final boolean[] over = new boolean[1];
        final int[] work = new int[1];
        Thread holder = new Thread() {
            public void run() {
                while (!over[0]) {
                    synchronized (door) {
                        for (int i = 0; i < 5000; i++) {
                            work[0] += i;
                        }
                    }
                }
            }
        };
        holder.start();
        Thread.sleep(20);
        long since = System.currentTimeMillis();
        for (int i = 0; i < 10; i++) {
            synchronized (door) {
                work[0]++;
            }
        }
        over[0] = true;
        holder.join();
        System.out.println(System.currentTimeMillis() - since < 2000 ? "let in" : "kept out");
    }

    static class Slow {
        static int value;
        static {
            try {
                Thread.sleep(50);
            } catch (InterruptedException e) {
                value = -1;
            }
            value += 9;
        }
    }
}
