/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public final class Font {
    public static final int STYLE_PLAIN = 0;
    public static final int STYLE_BOLD = 1;
    public static final int STYLE_ITALIC = 2;
    public static final int STYLE_UNDERLINED = 4;
    public static final int SIZE_SMALL = 8;
    public static final int SIZE_MEDIUM = 0;
    public static final int SIZE_LARGE = 16;
    public static final int FACE_SYSTEM = 0;
    public static final int FACE_MONOSPACE = 32;
    public static final int FACE_PROPORTIONAL = 64;
    public static final int FONT_STATIC_TEXT = 0;
    public static final int FONT_INPUT_TEXT = 1;

    private static final Font[] FONTS = new Font[128];

    final int number;     // style | size | face

    private Font(int number) {
        this.number = number;
    }

    public static Font getFont(int specifier) {
        if (specifier != FONT_STATIC_TEXT && specifier != FONT_INPUT_TEXT) {
            throw new IllegalArgumentException();
        }
        return getDefaultFont();
    }

    public static Font getDefaultFont() {
        return getFont(FACE_SYSTEM, STYLE_PLAIN, SIZE_MEDIUM);
    }

    public static synchronized Font getFont(int face, int style, int size) {
        if ((face != FACE_SYSTEM && face != FACE_MONOSPACE && face != FACE_PROPORTIONAL) || (style & ~7) != 0
                || (size != SIZE_SMALL && size != SIZE_MEDIUM && size != SIZE_LARGE)) {
            throw new IllegalArgumentException();
        }
        int number = face | style | size;
        if (FONTS[number] == null) {
            FONTS[number] = new Font(number);
        }
        return FONTS[number];
    }

    public int getStyle() {
        return number & 7;
    }

    public int getSize() {
        return number & 24;
    }

    public int getFace() {
        return number & 96;
    }

    public boolean isPlain() {
        return (number & 7) == 0;
    }

    public boolean isBold() {
        return (number & STYLE_BOLD) != 0;
    }

    public boolean isItalic() {
        return (number & STYLE_ITALIC) != 0;
    }

    public boolean isUnderlined() {
        return (number & STYLE_UNDERLINED) != 0;
    }

    public int getHeight() {
        return height(number);
    }

    public int getBaselinePosition() {
        return baseline(number);
    }

    public int charWidth(char c) {
        return charWidth(c, number);
    }

    public int charsWidth(char[] text, int from, int count) {
        return stringWidth(new String(text, from, count));
    }

    public int stringWidth(String text) {
        return width(text, 0, text.length(), number);
    }

    public int substringWidth(String text, int from, int count) {
        if (from < 0 || count < 0 || from > text.length() - count) {
            throw new StringIndexOutOfBoundsException();
        }
        return width(text, from, count, number);
    }

    private static native int width(String text, int from, int count, int number);

    private static native int charWidth(char c, int number);

    private static native int height(int number);

    private static native int baseline(int number);
}
