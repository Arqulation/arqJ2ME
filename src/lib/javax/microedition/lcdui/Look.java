/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

// How the phone's own screens look
final class Look {
    static final int PAPER = 0xf4f5f7;
    static final int INK = 0x1c2430;
    static final int DIM = 0x687284;
    static final int BAR = 0x24344c;
    static final int BAR_INK = 0xffffff;
    static final int CHOSEN = 0x2f6fd0;
    static final int CHOSEN_INK = 0xffffff;
    static final int EDGE = 0xb4bcc8;

    static final Font TEXT = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_MEDIUM);
    static final Font BOLD = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_MEDIUM);
    static final Font SMALL = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
    static final int BAR_HEIGHT = BOLD.getHeight() + 2;
    static final int SOFT_HEIGHT = SMALL.getHeight() + 2;
    static final int GAP = 3;

    private Look() {
    }

    // As much of the text as fits
    static String cut(Font f, String text, int width) {
        if (f.stringWidth(text) <= width) {
            return text;
        }
        int n = text.length();
        while (n > 0 && f.substringWidth(text, 0, n) + f.charWidth('.') * 2 > width) {
            n--;
        }
        return text.substring(0, n) + "..";
    }

    // Where the line that starts at from ends: at a break, or the last space that fits. next is where the next starts.
    static int lineEnd(Font f, String text, int from, int width) {
        int length = text.length();
        int space = -1;
        int wide = 0;
        for (int i = from; i < length; i++) {
            char c = text.charAt(i);
            if (c == '\n') {
                return i;
            }
            if (c == ' ') {
                space = i;
            }
            wide += f.charWidth(c);
            if (wide > width && i > from) {
                return space > from ? space : i;
            }
        }
        return length;
    }

    static int lineNext(String text, int end) {
        return end < text.length() && (text.charAt(end) == '\n' || text.charAt(end) == ' ') ? end + 1 : end;
    }

    // Draws the text on lines this wide, and gives how high it is; g is null to only measure
    static int wrapped(Graphics g, Font f, String text, int x, int y, int width, int align) {
        int from = 0;
        int high = 0;
        if (g != null) {
            g.setFont(f);
        }
        while (from < text.length()) {
            int end = lineEnd(f, text, from, width);
            if (g != null) {
                int at = align == Graphics.HCENTER ? x + width / 2 : align == Graphics.RIGHT ? x + width : x;
                g.drawSubstring(text, from, end - from, at, y + high, align | Graphics.TOP);
            }
            high += f.getHeight();
            from = lineNext(text, end);
        }
        return high;
    }
}
