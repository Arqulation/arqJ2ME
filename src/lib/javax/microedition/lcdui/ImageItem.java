/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public class ImageItem extends Item {
    public static final int LAYOUT_DEFAULT = 0;
    public static final int LAYOUT_LEFT = 1;
    public static final int LAYOUT_RIGHT = 2;
    public static final int LAYOUT_CENTER = 3;
    public static final int LAYOUT_NEWLINE_BEFORE = 0x100;
    public static final int LAYOUT_NEWLINE_AFTER = 0x200;

    private Image image;
    private String text;
    private final int mode;

    public ImageItem(String label, Image image, int layout, String altText) {
        this(label, image, layout, altText, PLAIN);
    }

    public ImageItem(String label, Image image, int layout, String altText, int mode) {
        super(label);
        if (mode < PLAIN || mode > BUTTON) {
            throw new IllegalArgumentException();
        }
        setLayout(layout);
        this.image = image;
        text = altText;
        this.mode = mode;
    }

    public Image getImage() {
        return image;
    }

    public void setImage(Image image) {
        this.image = image;
        update();
    }

    public String getAltText() {
        return text;
    }

    public void setAltText(String text) {
        this.text = text;
        update();
    }

    public int getAppearanceMode() {
        return mode;
    }

    boolean wide() {
        return false;
    }

    int contentWidth(int most) {
        return image == null ? 0 : image.width;
    }

    int contentHeight(int width) {
        return image == null ? 0 : image.height;
    }

    void paintItem(Graphics g, int width, int height, boolean focused) {
        if (image != null) {
            g.drawImage(image, 0, 0, 0);
        }
        if (focused) {
            g.setColor(Look.CHOSEN);
            g.drawRect(0, 0, width - 1, height - 1);
        }
    }

    void tappedAt(int x, int y) {
        if (standard != null && owner != null) {
            owner.command(standard);
        }
    }
}
