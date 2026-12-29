/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import java.io.UnsupportedEncodingException;

// Text as bytes and back
public final class Encoding {
    public static final int LATIN = 0;
    public static final int UTF8 = 1;
    public static final int UTF16 = 2;      // (the first two bytes say which way round, big end first without them)
    public static final int UTF16_BIG = 3;
    public static final int UTF16_LITTLE = 4;
    public static final int ASCII = 5;

    private static final int TABLES = 16;    // from here on, those whose letters are in a table: first the ones of a byte
    private static final int DOUBLES = TABLES + 12;     // and then of two
    private static final String[] NAMES = {
        "CP1251", "KOI8-R", "ISO-8859-5", "CP1250", "ISO-8859-2", "CP1252", "ISO-8859-15", "CP1253", "ISO-8859-7", "CP1254", "ISO-8859-9", "CP866", "GBK", "BIG5"
    };

    // A table's letter for a byte, or for two: the first one times 256 and the second. 0 for none
    private static native int letter(int table, int code);

    // And the other way
    private static native int code(int table, int letter);

    // Whether a byte begins a letter of two
    public static boolean isFirst(int b, int encoding) {
        return encoding >= DOUBLES && b > 0x80 && b < 0xff;
    }

    public static char letterOf(int code, int encoding) {
        int c = code < 0x80 ? code : letter(encoding - TABLES, code);
        return code >= 0x80 && c == 0 ? '\ufffd' : (char) c;
    }

    public static boolean hasTable(int encoding) {
        return encoding >= TABLES;
    }

    private Encoding() {
    }

    public static int find(String name) throws UnsupportedEncodingException {
        String n = name.toUpperCase().replace('_', '-');
        if (n.equals("UTF-8") || n.equals("UTF8")) {
            return UTF8;
        }
        if (n.equals("ISO-8859-1") || n.equals("ISO8859-1") || n.equals("LATIN1") || n.equals("ISO-LATIN-1")) {
            return LATIN;
        }
        if (n.equals("US-ASCII") || n.equals("ASCII")) {
            return ASCII;
        }
        if (n.equals("UTF-16") || n.equals("UNICODE") || n.equals("ISO-10646-UCS-2")) {
            return UTF16;
        }
        if (n.equals("UTF-16BE")) {
            return UTF16_BIG;
        }
        if (n.equals("UTF-16LE")) {
            return UTF16_LITTLE;
        }
        if (n.startsWith("WINDOWS-")) {
            n = "CP" + n.substring(8);
        } else if (n.startsWith("CP-") || n.startsWith("CP")) {
            n = "CP" + n.substring(n.startsWith("CP-") ? 3 : 2);
        } else if (n.startsWith("ISO8859-")) {
            n = "ISO-" + n.substring(3);
        } else if (n.equals("GB2312") || n.equals("GB18030") || n.equals("EUC-CN")) {
            n = "GBK";      // (which has all of the first, and most of the second)
        }
        for (int i = 0; i < NAMES.length; i++) {
            if (n.equals(NAMES[i]) || n.equals("CP936") && NAMES[i].equals("GBK") || n.equals("CP950") && NAMES[i].equals("BIG5")) {
                return TABLES + i;
            }
        }
        throw new UnsupportedEncodingException(name);
    }

    public static char[] decode(byte[] bytes, int from, int count, int encoding) {
        char[] chars = new char[encoding < UTF16 || encoding >= ASCII ? count : count / 2];
        int n = 0;
        int end = from + count;
        if (encoding == LATIN || encoding == ASCII) {
            for (int i = from; i < end; i++) {
                chars[n++] = (char) (bytes[i] & 0xff);
            }
            return chars;
        }
        if (encoding >= TABLES) {
            for (int i = from; i < end; i++) {
                int b = bytes[i] & 0xff;
                if (isFirst(b, encoding) && i + 1 < end) {
                    char c = letterOf(b << 8 | bytes[i + 1] & 0xff, encoding);
                    i += c == '\ufffd' && bytes[i + 1] >= 0 ? 0 : 1;    // (a letter of one byte after it stays)
                    chars[n++] = c;
                } else {
                    chars[n++] = letterOf(b, encoding);
                }
            }
        } else if (encoding == UTF8) {
            for (int i = from; i < end;) {
                int b = bytes[i++] & 0xff;
                int more = b < 0x80 ? 0 : b >= 0xc2 && b < 0xe0 ? 1 : b >= 0xe0 && b < 0xf0 ? 2 : b >= 0xf0 && b < 0xf5 ? 3 : -1;
                int c = more <= 0 ? b : b & 0x3f >> more;
                boolean good = more >= 0 && i + more <= end;
                for (int k = 0; good && k < more; k++) {
                    good = (bytes[i + k] & 0xc0) == 0x80;
                    c = c << 6 | bytes[i + k] & 0x3f;
                }
                if (!good) {
                    chars[n++] = '\ufffd';
                    continue;
                }
                i += more;
                if (c >= 0x10000) {
                    chars[n++] = (char) (0xd800 + (c - 0x10000 >> 10));
                    chars[n++] = (char) (0xdc00 + (c & 0x3ff));
                } else {
                    chars[n++] = (char) c;
                }
            }
        } else {
            boolean little = encoding == UTF16_LITTLE;
            int i = from;
            if (encoding == UTF16 && count >= 2) {
                int first = (bytes[i] & 0xff) << 8 | bytes[i + 1] & 0xff;
                little = first == 0xfffe;
                i += first == 0xfffe || first == 0xfeff ? 2 : 0;
            }
            for (; i + 1 < end; i += 2) {
                chars[n++] = (char) (little ? (bytes[i + 1] & 0xff) << 8 | bytes[i] & 0xff : (bytes[i] & 0xff) << 8 | bytes[i + 1] & 0xff);
            }
        }
        if (n == chars.length) {
            return chars;
        }
        char[] right = new char[n];
        System.arraycopy(chars, 0, right, 0, n);
        return right;
    }

    public static byte[] encode(char[] chars, int from, int count, int encoding) {
        int end = from + count;
        if (encoding == LATIN || encoding == ASCII) {
            byte[] bytes = new byte[count];
            int most = encoding == ASCII ? 0x7f : 0xff;
            for (int i = 0; i < count; i++) {
                char c = chars[from + i];
                bytes[i] = (byte) (c <= most ? c : '?');
            }
            return bytes;
        }
        if (encoding >= TABLES) {
            byte[] bytes = new byte[encoding >= DOUBLES ? count * 2 : count];
            int n = 0;
            for (int i = from; i < end; i++) {
                int c = chars[i];
                int code = c < 0x80 ? c : code(encoding - TABLES, c);
                code = code == 0 && c != 0 ? '?' : code;
                if (code > 0xff) {
                    bytes[n++] = (byte) (code >> 8);
                }
                bytes[n++] = (byte) code;
            }
            if (n < bytes.length) {
                byte[] right = new byte[n];
                System.arraycopy(bytes, 0, right, 0, n);
                bytes = right;
            }
            return bytes;
        }
        if (encoding != UTF8) {
            int mark = encoding == UTF16 ? 2 : 0;
            byte[] bytes = new byte[count * 2 + mark];
            int little = encoding == UTF16_LITTLE ? 1 : 0;
            if (mark != 0) {
                bytes[0] = (byte) 0xfe;
                bytes[1] = (byte) 0xff;
            }
            for (int i = 0; i < count; i++) {
                bytes[mark + i * 2 + little] = (byte) (chars[from + i] >> 8);
                bytes[mark + i * 2 + 1 - little] = (byte) chars[from + i];
            }
            return bytes;
        }
        byte[] bytes = null;
        for (int pass = 0;; pass++) {   // (counted first, then written)
            int n = 0;
            for (int i = from; i < end; i++) {
                int c = chars[i];
                if (c >= 0xd800 && c < 0xdc00 && i + 1 < end && chars[i + 1] >= 0xdc00 && chars[i + 1] < 0xe000) {
                    c = 0x10000 + (c - 0xd800 << 10) + chars[++i] - 0xdc00;
                }
                int more = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
                if (pass == 1) {
                    bytes[n] = (byte) (more == 0 ? c : 0xff00 >> more + 1 & 0xff | c >> 6 * more);
                    for (int k = 1; k <= more; k++) {
                        bytes[n + k] = (byte) (0x80 | c >> 6 * (more - k) & 0x3f);
                    }
                }
                n += 1 + more;
            }
            if (pass == 1) {
                return bytes;
            }
            bytes = new byte[n];
        }
    }
}
