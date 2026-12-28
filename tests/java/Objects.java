/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Classes, calls, arrays and exceptions
public class Objects {
    interface Shape {
        int SIDES = Objects.say("Shape's constants", 4);

        String name();

        int area(int scale);
    }

    static abstract class Base implements Shape {
        static {
            System.out.println("Base starts");
        }

        protected int size;
        long big = 1L << 40;

        Base(int size) {
            this.size = size;
            System.out.println("made " + name() + " " + big);
        }

        public String name() {
            return "base";
        }

        public String twice() {
            return name() + name();
        }
    }

    static class Square extends Base {
        static int made;
        static {
            System.out.println("Square starts");
        }

        double weight = 2.5;

        Square(int size) {
            super(size);
            made++;
        }

        public String name() {
            return "square of " + size + " " + weight;
        }

        public int area(int scale) {
            return size * size * scale;
        }

        public String twice() {
            return "(" + super.twice() + ")";
        }
    }

    static class Cube extends Square implements Runnable {
        Cube(int size) {
            super(size);
        }

        public int area(int scale) {
            return super.area(scale) * 6;
        }

        public void run() {
            System.out.println("cube runs");
        }
    }

    static class Lazy {
        static final int CONSTANT = 5;      // (doesn't start the class)
        static int variable = say("Lazy starts", 6);
    }

    static class Broken {
        static int v = 1 / zero();

        static int zero() {
            return 0;
        }
    }

    static int say(String text, int v) {
        System.out.println(text);
        return v;
    }

    static class Special extends RuntimeException {
        final int code;

        Special(int code) {
            super("special " + code);
            this.code = code;
        }
    }

    static int depth;

    static void deeper() {
        depth++;
        deeper();
    }

    static int finals(int how) {
        int v = how;
        try {
            if (how == 0) {
                return v;
            }
            if (how == 1) {
                throw new Special(7);
            }
            int[] none = null;
            if (how == 2) {
                return none[0];
            }
            v = 10;
        } catch (Special e) {
            v += e.code;
            return v;
        } catch (NullPointerException e) {
            return -5;
        } finally {
            v = 100;
            System.out.println("finally " + how);
        }
        return v;
    }

    static void caught(int which) {
        try {
            switch (which) {
                case 0:
                    int[][] rows = new int[3][];
                    rows[2][0] = 1;
                    break;
                case 1:
                    System.out.println(new int[2][3][2].length);
                    System.out.println(new int[4][-1].length);
                    break;
                case 2:
                    Object o = "text";
                    System.out.println(((Integer) o).intValue());
                    break;
                case 3:
                    Object[] strings = new String[2];
                    strings[0] = "fine";
                    strings[1] = new Integer(1);
                    break;
                case 4:
                    System.out.println(new int[5][5][5].getClass().getName());
                    break;
                case 5:
                    System.out.println("abc".charAt(3));
                    break;
                case 6:
                    synchronized (Objects.class) {
                        throw new Special(3);
                    }
                case 7:
                    Objects.class.notify();
                    break;
                case 8:
                    System.arraycopy(new int[4], 2, new int[4], 3, 2);
                    break;
                case 9:
                    System.arraycopy(new int[4], 0, new long[4], 0, 2);
                    break;
                case 10:
                    Class.forName("no.such.Class");
                    break;
                case 11:
                    throw null;
                default:
                    System.out.println(5 % (which - which));
            }
        } catch (IllegalMonitorStateException e) {
            System.out.println("monitor");
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("index");
        } catch (NegativeArraySizeException e) {
            System.out.println("negative " + e.getMessage());
        } catch (ClassCastException e) {
            System.out.println("cast");
        } catch (Special e) {
            System.out.println(e.getMessage());
        } catch (ClassNotFoundException e) {
            System.out.println("not found " + e.getMessage());
        } catch (RuntimeException e) {
            System.out.println(e.getClass().getName());
        }
    }

    static String which(Object o) {
        return (o instanceof Object ? "O" : "-") + (o instanceof Shape ? "S" : "-") + (o instanceof Base ? "B" : "-") + (o instanceof Cube ? "C" : "-")
                + (o instanceof Runnable ? "R" : "-") + (o instanceof Object[] ? "A" : "-") + (o instanceof int[] ? "I" : "-")
                + (o instanceof Shape[] ? "T" : "-") + (o instanceof int[][] ? "J" : "-");
    }

    static int choose(int v) {
        switch (v) {
            case -1: return 10;
            case 0: return 11;
            case 1: return 12;
            case 3: return 13;
            default: return 14;
        }
    }

    static int search(int v) {
        switch (v) {
            case -1000000: return 1;
            case 5: return 2;
            case 77: return 3;
            case 1 << 30: return 4;
            default: return 5;
        }
    }

    public static void main(String[] args) throws Exception {
        System.out.println(Lazy.CONSTANT);
        System.out.println(Lazy.variable);
        Shape[] shapes = { new Square(3), new Cube(2), new Base(1) {
            public int area(int scale) {
                return -scale;
            }
        } };
        for (int i = 0; i < shapes.length; i++) {
            System.out.println(shapes[i].name() + " " + shapes[i].area(2) + " " + ((Base) shapes[i]).twice() + " " + Square.made);
        }
        System.out.println(Shape.SIDES);
        Object[] things = { null, new Object(), shapes[0], shapes[1], new int[0], new int[1][1], shapes, new Cube[1], new Shape[1][1], "s" };
        for (int i = 0; i < things.length; i++) {
            System.out.println(which(things[i]) + (things[i] == null ? "" : " " + things[i].getClass().getName()));
        }
        for (int i = 0; i < 4; i++) {
            System.out.println(finals(i));
        }
        for (int i = 0; i <= 12; i++) {
            caught(i);
        }
        try {
            deeper();
        } catch (StackOverflowError e) {
            System.out.println("deep enough " + (depth > 500));
        }
        for (int i = 0; i < 2; i++) {
            try {
                System.out.println(Broken.v);
            } catch (NoClassDefFoundError e) {
                System.out.println("broken");
            } catch (Throwable e) {
                System.out.println("breaking");
            }
        }
        for (int i = -2; i < 5; i++) {
            System.out.print(choose(i) + " ");
        }
        System.out.println(search(-1000000) + " " + search(5) + " " + search(6) + " " + search(77) + " " + search(1 << 30) + " " + search(-1 << 31));
        ((Runnable) Class.forName("java.lang.Thread").newInstance()).run();
        Class c = Class.forName("Objects$Fresh");
        System.out.println(c.newInstance());
        try {
            Class.forName("Objects$Cube").newInstance();
        } catch (InstantiationException e) {
            System.out.println("no constructor");
        }
        System.out.println(c.isInstance(things) + " " + Object.class.isAssignableFrom(c) + " " + Shape.class.isInterface() + " " + new int[1].getClass().isArray());
        System.out.println(things.getClass() == new Object[1].getClass());
        int[][][] cube = new int[3][4][];
        cube[2][3] = new int[] { 1, 2, 3 };
        System.out.println(cube[2][3][1] + " " + cube[0].length + " " + (cube[1][1] == null));
        byte[] bytes = { 1, -1, 127, -128 };
        boolean[] flags = new boolean[3];
        flags[1] = true;
        char[] chars = { 'a', '\uffff' };
        short[] shorts = { -5, 5 };
        long[] longs = { 1L << 60, -1 };
        double[] doubles = { 1.5, -0.0 };
        bytes[0] += 127;
        chars[0]++;
        shorts[1] <<= 13;
        longs[1]--;
        doubles[0] *= 3;
        System.out.println(bytes[0] + " " + bytes[1] + " " + flags[1] + flags[2] + " " + chars[0] + (int) chars[1] + " " + shorts[1] + " " + longs[1] + " " + doubles[0]);
        long l = 5;
        long m = l++ + ++l;
        System.out.println(l + " " + m);
        System.arraycopy(bytes, 0, bytes, 1, 3);
        System.out.println(bytes[0] + " " + bytes[1] + " " + bytes[2] + " " + bytes[3]);
        results();
        packages();
    }

    // Methods with no variables, whose results go where their own frame was
    static long wide() {
        return 0x123456789ABCDEFL;
    }

    static double half() {
        return 0.5;
    }

    static synchronized long locked() {
        return wide() + 1;
    }

    static void nothing() {
    }

    static int deep(int n) {
        return n == 0 ? 0 : 1 + deep(n - 1);
    }

    static void results() {
        long sum = 0;
        for (int i = 0; i < 3; i++) {
            nothing();
            sum += wide() + (long) (half() * 4) + locked();
        }
        System.out.println(sum + " " + wide() + " " + half() + " " + locked() + " " + deep(50));
        try {
            deep(10000000);
        } catch (StackOverflowError e) {
            System.out.println("too deep, and back to " + deep(20) + " " + wide());
        }
    }

    interface Named {
        String name();
    }

    static class Elsewhere extends apart.Base implements Named {
        public String name() {
            return "the game's";
        }

        protected String open() {
            return "replaced";
        }
    }

    static void packages() {
        Elsewhere e = new Elsewhere();
        System.out.println(e.both() + "; " + e.name() + "; " + ((Named) e).name());
        System.out.println(new com.nokia.mid.ui.TactileFeedback().both());
    }

    public static class Fresh {
        static {
            System.out.println("Fresh starts");
        }

        public Fresh() {
            System.out.println("fresh");
        }

        public String toString() {
            return "Fresh!";
        }
    }
}
