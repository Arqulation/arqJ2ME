/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

import java.io.*;
import java.util.*;

// Strings, streams and collections
public class Texts {
    static void strings() throws Exception {
        String s = "The quick brown fox jumps over the lazy dog";
        System.out.println(s.length() + " " + s.hashCode() + " " + s.indexOf('q') + " " + s.indexOf("fox") + " " + s.indexOf("cat") + " " + s.lastIndexOf('o')
                + " " + s.lastIndexOf('T') + " " + s.indexOf('o', 13) + " " + s.indexOf("the", 5) + " " + s.indexOf("", 100) + " " + s.indexOf("dog", -3));
        System.out.println(s.substring(4, 9) + "|" + s.substring(40) + "|" + s.toUpperCase() + "|" + s.toLowerCase() + "|" + s.replace('o', '0'));
        System.out.println(s.startsWith("The") + " " + s.startsWith("quick", 4) + " " + s.endsWith("dog") + " " + s.endsWith("cat") + " " + "abc".compareTo("abd")
                + " " + "abc".compareTo("ab") + " " + "b".compareTo("abc") + " " + "ABC".equalsIgnoreCase("aBc") + " " + s.equals(new String(s.toCharArray())));
        System.out.println("  trim me\t\n".trim() + "|" + "".trim() + "|" + "a".concat("b") + "|" + "x".concat("") + "|" + s.regionMatches(true, 4, "QUICK", 0, 5));
        String joined = new StringBuffer("qui").append("ck").toString();
        System.out.println((joined == "quick") + " " + (joined.intern() == "quick") + " " + ("qu" + "ick" == "quick"));
        String own = String.valueOf(System.currentTimeMillis() & 0) + "-own";
        System.out.println((own.intern() == ("0" + "-own").intern()) + " " + (own.intern() == own));
        for (int i = 0; i < 200; i++) {
            String a = ("n" + i).intern();
            if (a != ("n" + i).intern()) {
                System.out.println("two of " + a);
            }
        }
        System.out.println("\u00c9T\u00c9 \u0416 \u03a9".toLowerCase().equals("\u00e9t\u00e9 \u0436 \u03c9") + " " + "stra\u00dfe".length());
        StringBuffer b = new StringBuffer();
        b.append(1).append('c').append(2L).append(1.5f).append(2.25).append(true).append((Object) null).append(new char[] { 'x', 'y' });
        System.out.println(b + " " + b.length());
        String kept = b.toString();
        b.insert(0, "start ").insert(6, 42).insert(8, ' ').deleteCharAt(0).delete(2, 4).setCharAt(0, 'T');
        System.out.println(b + " | " + kept);
        System.out.println(b.reverse());
        b.setLength(5);
        System.out.println(b + "|" + b.charAt(4) + " " + new StringBuffer(10).capacity());
        byte[] utf = "a\u00e9\u20ac\u0000z".getBytes("UTF-8");
        for (int i = 0; i < utf.length; i++) {
            System.out.print((utf[i] & 255) + " ");
        }
        System.out.println(new String(utf, "UTF-8").equals("a\u00e9\u20ac\u0000z") + " " + new String(new byte[] { 65, 66, 67, 68 }, 1, 2));
        System.out.println(new String("\ud83d\ude00!".getBytes("UTF-8"), "UTF-8").equals("\ud83d\ude00!") + " " + "\ud83d\ude00".getBytes("UTF-8").length);
        System.out.println(new String("\u1234x".getBytes("UTF-16BE"), "UTF-16BE").equals("\u1234x"));
        String[] tables = { "windows-1251", "KOI8-R", "ISO-8859-5", "windows-1250", "ISO-8859-2", "windows-1252", "ISO-8859-15", "GBK", "Big5" };
        String words = "Az \u041f\u0440\u0438\u0432\u0435\u0442 \u4f60\u597d\u4e2d \u0159\u00e9\u20ac";
        for (int i = 0; i < tables.length; i++) {
            byte[] some = (tables[i].equals("Big5") ? "Az \u4f60\u597d\u4e2d" : words).getBytes(tables[i]);
            System.out.print(tables[i] + " " + some.length);
            for (int k = 0; k < some.length; k++) {
                System.out.print(" " + (some[k] & 255));
            }
            String back = new String(some, tables[i]);
            StringBuffer read = new StringBuffer();
            InputStreamReader r = new InputStreamReader(new ByteArrayInputStream(some), tables[i]);
            for (int c = r.read(); c >= 0; c = r.read()) {
                read.append((char) c);
            }
            System.out.println(" " + back.length() + " " + back.hashCode() + " " + back.equals(read.toString()));
        }
        try {
            "x".getBytes("NO-SUCH");
        } catch (UnsupportedEncodingException e) {
            System.out.println("no such encoding");
        }
        System.out.println(Character.digit('f', 16) + " " + Character.digit('g', 16) + " " + Character.isDigit('5') + " " + Character.isUpperCase('A')
                + Character.isLowerCase('A') + " " + Character.toUpperCase('z') + " " + new Character('c') + new Boolean(true) + new Byte((byte) -3));
        System.out.println(new Integer(5).equals(new Integer(5)) + " " + new Long(1L << 33).hashCode() + " " + new Double(1.5).hashCode() + " " + new Float(1.5f).hashCode()
                + " " + "x".equals(null) + " " + Boolean.TRUE.hashCode());
    }

    static void streams() throws Exception {
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        DataOutputStream out = new DataOutputStream(bytes);
        out.writeInt(-123456789);
        out.writeLong(Long.MIN_VALUE + 5);
        out.writeShort(-2);
        out.writeChar('\u20ac');
        out.writeByte(200);
        out.writeBoolean(true);
        out.writeFloat(1.1f);
        out.writeDouble(-1e100);
        out.writeUTF("h\u00e9\u20ac\u0000");
        out.writeChars("ab");
        byte[] all = bytes.toByteArray();
        int sum = 0;
        for (int i = 0; i < all.length; i++) {
            sum = sum * 31 + all[i];
        }
        System.out.println(all.length + " " + sum);
        DataInputStream in = new DataInputStream(new ByteArrayInputStream(all));
        System.out.println(in.readInt() + " " + in.readLong() + " " + in.readShort() + " " + (int) in.readChar() + " " + in.readUnsignedByte() + " " + in.readBoolean()
                + " " + in.readFloat() + " " + in.readDouble() + " " + in.readUTF().equals("h\u00e9\u20ac\u0000") + " " + in.skipBytes(3) + " " + in.available() + " " + in.read()
                + " " + in.read());
        try {
            in.readInt();
        } catch (EOFException e) {
            System.out.println("the end");
        }
        Reader reader = new InputStreamReader(new ByteArrayInputStream("\u00e9\u20acx".getBytes("UTF-8")), "UTF-8");
        System.out.println(reader.read() + " " + reader.read() + " " + reader.read() + " " + reader.read());
        ByteArrayOutputStream written = new ByteArrayOutputStream();
        Writer writer = new OutputStreamWriter(written, "UTF-8");
        writer.write("\u20ac");
        writer.write('!');
        writer.close();
        System.out.println(written.size());
    }

    static void collections() {
        Vector v = new Vector();
        for (int i = 0; i < 25; i++) {
            v.addElement(new Integer(i * 7 % 13));
        }
        v.insertElementAt("in", 3);
        v.removeElementAt(0);
        v.removeElement(new Integer(5));
        v.setElementAt(null, 1);
        System.out.println(v + " " + v.size() + " " + v.indexOf(new Integer(1)) + " " + v.lastIndexOf(new Integer(1)) + " " + v.contains("in") + " " + v.indexOf(null));
        try {
            v.elementAt(v.size());
        } catch (ArrayIndexOutOfBoundsException e) {
            System.out.println("past the end");
        }
        Stack s = new Stack();
        s.push("a");
        s.push("b");
        System.out.println(s.search("a") + " " + s.pop() + s.peek() + s.pop() + s.empty());
        try {
            s.pop();
        } catch (EmptyStackException e) {
            System.out.println("empty");
        }
        Hashtable h = new Hashtable();
        for (int i = 0; i < 100; i++) {
            h.put("key" + i, new Integer(i));
        }
        for (int i = 0; i < 100; i += 3) {
            h.remove("key" + i);
        }
        h.put("key1", "one");
        int sum = 0;
        int count = 0;
        for (Enumeration e = h.keys(); e.hasMoreElements(); count++) {
            sum += e.nextElement().hashCode();
        }
        System.out.println(h.size() + " " + count + " " + sum + " " + h.get("key1") + " " + h.get("key3") + " " + h.containsKey("key4") + " " + h.contains("one"));
        Random r = new Random(42);
        System.out.println(r.nextInt() + " " + r.nextInt(100) + " " + r.nextInt(64) + " " + r.nextLong() + " " + r.nextFloat() + " " + r.nextDouble());
        r.setSeed(-1);
        for (int i = 0; i < 1000; i++) {
            sum = sum * 31 + r.nextInt(1 << 30 | 1) + Math.abs(r.nextInt() % 10);
        }
        System.out.println(sum);
    }

    static void dates() {
        long[] times = { 0, 951782400000L, 951868799999L, 1000000000000L, -1, -2208988800001L, 4102444800000L, 1709164800000L };
        for (int i = 0; i < times.length; i++) {
            Calendar c = Calendar.getInstance(TimeZone.getTimeZone("GMT"));
            c.setTime(new Date(times[i]));
            System.out.println(c.get(Calendar.YEAR) + "-" + (c.get(Calendar.MONTH) + 1) + "-" + c.get(Calendar.DATE) + " " + c.get(Calendar.DAY_OF_WEEK) + " "
                    + c.get(Calendar.HOUR_OF_DAY) + ":" + c.get(Calendar.MINUTE) + ":" + c.get(Calendar.SECOND) + "." + c.get(Calendar.MILLISECOND) + " "
                    + c.get(Calendar.HOUR) + (c.get(Calendar.AM_PM) == Calendar.PM ? "pm" : "am"));
            c.set(Calendar.DATE, 1);
            c.set(Calendar.YEAR, 2004);
            c.set(Calendar.MONTH, Calendar.MARCH);
            c.set(Calendar.HOUR_OF_DAY, 5);
            c.set(Calendar.MINUTE, 6);
            c.set(Calendar.SECOND, 7);
            c.set(Calendar.MILLISECOND, 8);
            System.out.println(c.getTime().getTime());
        }
    }

    public static void main(String[] args) throws Exception {
        strings();
        streams();
        collections();
        dates();
    }
}
