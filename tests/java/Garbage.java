/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

import java.lang.ref.WeakReference;
import java.util.*;

// Far more objects than the heap holds, with a tree and a table kept all the while
public class Garbage {
    static class Node {
        Node left;
        Node right;
        int value;
        byte[] load;
    }

    static Node tree(int depth, int value) {
        Node n = new Node();
        n.value = value;
        n.load = new byte[value % 50];
        if (depth > 0) {
            n.left = tree(depth - 1, value * 2);
            n.right = tree(depth - 1, value * 2 + 1);
        }
        return n;
    }

    static int sum(Node n) {
        return n == null ? 0 : n.value * 31 + n.load.length + sum(n.left) * 7 + sum(n.right);
    }

    public static void main(String[] args) {
        Node kept = tree(12, 1);
        int whole = sum(kept);
        Hashtable table = new Hashtable();
        int sum = 0;
        for (int round = 0; round < 60; round++) {
            Node n = tree(9, round);
            sum = sum * 31 + sum(n);
            table.put(new Integer(round % 20), n);
            int[][] grid = new int[50][60];
            grid[round % 50][round] = round;
            sum += grid[round % 50][round];
            String text = "";
            for (int i = 0; i < 60; i++) {
                text += i;
            }
            sum += text.hashCode();
            byte[] large = new byte[200000 + round * 1000];
            large[large.length - 1] = 5;
            sum += large[large.length - 1] + large[round];
        }
        System.out.println(sum + " " + (sum(kept) == whole) + " " + table.size());
        Object strong = new Object();
        WeakReference held = new WeakReference(strong);
        WeakReference loose = new WeakReference(new int[100]);
        byte[] much = new byte[400000];   // (a collection that's asked for is skipped when there's little to win)
        much = null;
        for (int i = 0; i < 40; i++) {
            new Object();   // (the last few made are never taken)
        }
        System.gc();
        System.out.println((held.get() == strong) + " " + (loose.get() == null));
        Vector all = new Vector();
        try {
            for (;;) {
                all.addElement(new int[25000]);
            }
        } catch (OutOfMemoryError e) {
            int n = all.size();
            all = null;
            System.out.println("full " + (n > 10));
        }
        System.out.println(new int[100000].length + " " + (sum(kept) == whole));
        Runtime r = Runtime.getRuntime();
        System.out.println(r.freeMemory() > 0 && r.freeMemory() < r.totalMemory());
    }
}
