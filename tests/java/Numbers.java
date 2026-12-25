/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Every arithmetic and conversion instruction on many values, with the sums of what they give
public class Numbers {
    static long sum;
    static long seed = 12345;

    static void add(long v) {
        sum = (sum ^ v) * 1099511628211L + (sum >>> 29);
    }

    static void addF(float v) {
        add(Float.floatToIntBits(v));
    }

    static void addD(double v) {
        add(Double.doubleToLongBits(v));
    }

    static void show(String what) {
        System.out.println(what + " " + Long.toString(sum, 16));
        sum = 0;
    }

    static long next() {
        seed = seed * 6364136223846793005L + 1442695040888963407L;
        return seed ^ seed >>> 31;
    }

    static final int[] INTS = { 0, 1, -1, 2, -2, 7, 31, 32, 33, 63, 64, 127, 128, -128, 255, 256, 32767, 32768, -32768, 65535,
        65536, 0x7fffffff, 0x80000000, 0x55555555, 0xaaaaaaaa };
    static final double[] DOUBLES = { 0, -0.0, 1, -1, 0.5, 1.5, 2.5, -2.5, 1e-320, 1e308, -1e308, 1 / 3.0, 2147483647.0, 2147483648.0,
        -2147483649.0, 9.3e18, -9.3e18, 1.0 / 0, -1.0 / 0, 0.0 / 0, 3.14159, 1e10, 123456789.125, 4294967296.0, 1e-10, 1.17e-38, 3.5e38 };

    static void ints(int a, int b) {
        add(a + b);
        add(a - b);
        add(a * b);
        try {
            add(a / b);
            add(a % b);
        } catch (ArithmeticException e) {
            add(99);
        }
        add(a & b);
        add(a | b);
        add(a ^ b);
        add(a << b);
        add(a >> b);
        add(a >>> b);
        add(-a);
        add(~a);
        add((byte) a);
        add((char) a);
        add((short) a);
        add(a < b ? 1 : 0);
        add(a <= b ? 1 : 0);
        add(a == b ? 1 : 0);
        add(a > b ? 1 : 0);
        add(a >= b ? 1 : 0);
        add(a != b ? 1 : 0);
        addF(a);
        addD(a);
        add((long) a);
    }

    static void longs(long a, long b) {
        add(a + b);
        add(a - b);
        add(a * b);
        try {
            add(a / b);
            add(a % b);
        } catch (ArithmeticException e) {
            add(98);
        }
        add(a & b);
        add(a | b);
        add(a ^ b);
        add(a << (int) b);
        add(a >> (int) b);
        add(a >>> (int) b);
        add(-a);
        add((int) a);
        add(a < b ? 1 : 0);
        add(a == b ? 1 : 0);
        add(a > b ? 1 : 0);
        addF(a);
        addD(a);
    }

    static void floats(float a, float b) {
        addF(a + b);
        addF(a - b);
        addF(a * b);
        addF(a / b);
        addF(a % b);
        addF(-a);
        addD(a);
        add((int) a);
        add((long) a);
        add((a < b ? 1 : 0) + (a <= b ? 2 : 0) + (a == b ? 4 : 0) + (a > b ? 8 : 0) + (a >= b ? 16 : 0) + (a != b ? 32 : 0));
        addF(Math.max(a, b));
        addF(Math.min(a, b));
        addF(Math.abs(a));
    }

    static void doubles(double a, double b) {
        addD(a + b);
        addD(a - b);
        addD(a * b);
        addD(a / b);
        addD(a % b);
        addD(-a);
        addF((float) a);
        add((int) a);
        add((long) a);
        add((byte) a);
        add((a < b ? 1 : 0) + (a <= b ? 2 : 0) + (a == b ? 4 : 0) + (a > b ? 8 : 0) + (a >= b ? 16 : 0) + (a != b ? 32 : 0));
        addD(Math.max(a, b));
        addD(Math.min(a, b));
        addD(Math.abs(a));
        addD(Math.ceil(a));
        addD(Math.floor(a));
        addD(Math.sqrt(a));
    }

    // Within a hair of the desktop's, whose last digit isn't promised
    static void trigonometry() {
        double worst = 0;
        for (int i = -4000; i <= 4000; i++) {
            double a = i * 0.0317;
            double s = Math.sin(a);
            double c = Math.cos(a);
            worst = Math.max(worst, Math.abs(s * s + c * c - 1));
            if (Math.abs(c) > 0.01) {
                worst = Math.max(worst, Math.abs(Math.tan(a) - s / c) * Math.abs(c * c));
            }
            worst = Math.max(worst, Math.abs(Math.sin(a + a) - 2 * s * c));
        }
        System.out.println("identities " + (worst < 1e-14));
        double[] angles = { 0, 1, -1, 0.5, 100, 1e5, 3, Math.PI, Math.PI / 2, Math.PI / 4, 1e-9 };
        for (int i = 0; i < angles.length; i++) {
            double[] v = { Math.sin(angles[i]), Math.cos(angles[i]), Math.tan(angles[i] / 2) };
            for (int k = 0; k < 3; k++) {
                System.out.print(Math.floor(v[k] * 1e12 + 0.5) / 1e12 + (k < 2 ? " " : "\n"));
            }
        }
    }

    static void text() {
        for (int i = 0; i < DOUBLES.length; i++) {
            System.out.println(DOUBLES[i] + " " + (float) DOUBLES[i]);
        }
        System.out.println(Double.MAX_VALUE + " " + Double.MIN_VALUE + " " + Float.MAX_VALUE + " " + Float.MIN_VALUE + " " + 0.001 + " "
                + 0.00099 + " " + 9999999.0 + " " + 1e7 + " " + 100f + " " + 1.0E23 + " " + 2.0E-3f);
        for (int i = 0; i < 3000; i++) {
            double d = Double.longBitsToDouble(next());
            float f = Float.intBitsToFloat((int) next());
            if (d != d || f != f) {
                continue;
            }
            String a = Double.toString(d);
            String b = Float.toString(f);
            add(a.hashCode());
            add(b.hashCode());
            if (Double.parseDouble(a) != d || Float.parseFloat(b) != f) {
                System.out.println("wrong: " + a + " " + b);
            }
            double small = (next() >> 40) / 1000.0;
            add(Double.toString(small).hashCode());
        }
        show("text");
        String[] numbers = { "1", " 2.5 ", "-3e2", ".5", "5.", "1e400", "-1e-400", "4.9e-324", "2.4e-324", "2.5e-324", "1.7976931348623157e308",
            "1.7976931348623159e308", "9007199254740993", "9007199254740992.9999999999999999999", "0.1f", "3d", "x", "", "1e", "--1", "1.2.3",
            "2.2250738585072011e-308", "123456789012345678901234567890", "0.000000000000000000000000000000000000000000001" };
        for (int i = 0; i < numbers.length; i++) {
            try {
                System.out.println(Double.parseDouble(numbers[i]) + " " + Float.parseFloat(numbers[i]));
            } catch (NumberFormatException e) {
                System.out.println("no number: " + numbers[i]);
            }
        }
    }

    static void integers() {
        for (int i = 0; i < INTS.length; i++) {
            int v = INTS[i];
            System.out.println(v + " " + Integer.toHexString(v) + " " + Integer.toOctalString(v) + " " + Integer.toBinaryString(v) + " "
                    + Integer.toString(v, 36) + " " + Long.toString((long) v << 31, 7));
        }
        String[] numbers = { "0", "-0", "12", "-2147483648", "2147483647", "2147483648", "-2147483649", "", "-", "+", "12a", "9223372036854775807",
            "-9223372036854775808", "9223372036854775808", "7f" };
        for (int i = 0; i < numbers.length; i++) {
            for (int radix = 10; radix <= 16; radix += 6) {
                String text = numbers[i] + "/" + radix + ":";
                try {
                    text += Integer.parseInt(numbers[i], radix);
                } catch (NumberFormatException e) {
                    text += "no";
                }
                try {
                    text += " " + Long.parseLong(numbers[i], radix);
                } catch (NumberFormatException e) {
                    text += " no";
                }
                System.out.println(text);
            }
        }
        System.out.println(Long.MIN_VALUE + " " + Long.MAX_VALUE + " " + Byte.parseByte("-128") + " " + Short.parseShort("7fff", 16));
    }

    public static void main(String[] args) {
        for (int i = 0; i < INTS.length; i++) {
            for (int j = 0; j < INTS.length; j++) {
                ints(INTS[i], INTS[j]);
                longs(INTS[i], INTS[j]);
                longs((long) INTS[i] << 32, INTS[j]);
                longs(INTS[i], (long) INTS[j] << 31);
            }
        }
        show("ints");
        for (int i = 0; i < 20000; i++) {
            ints((int) next(), (int) next() >> (int) (next() & 31));
            longs(next(), next() >> (int) (next() & 63));
        }
        show("more ints");
        for (int i = 0; i < DOUBLES.length; i++) {
            for (int j = 0; j < DOUBLES.length; j++) {
                doubles(DOUBLES[i], DOUBLES[j]);
                floats((float) DOUBLES[i], (float) DOUBLES[j]);
            }
        }
        show("doubles");
        for (int i = 0; i < 20000; i++) {
            doubles(Double.longBitsToDouble(next()), Double.longBitsToDouble(next()));
            doubles((int) next() / 256.0, (int) next() / 65536.0);
            floats(Float.intBitsToFloat((int) next()), Float.intBitsToFloat((int) next()));
            floats((int) next() / 256f, (int) next() / 4096f);
        }
        show("more doubles");
        trigonometry();
        text();
        integers();
    }
}
