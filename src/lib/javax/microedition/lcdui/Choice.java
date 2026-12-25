/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

public interface Choice {
    int EXCLUSIVE = 1;
    int MULTIPLE = 2;
    int IMPLICIT = 3;
    int POPUP = 4;
    int TEXT_WRAP_DEFAULT = 0;
    int TEXT_WRAP_ON = 1;
    int TEXT_WRAP_OFF = 2;

    int size();

    String getString(int at);

    Image getImage(int at);

    int append(String text, Image image);

    void insert(int at, String text, Image image);

    void delete(int at);

    void deleteAll();

    void set(int at, String text, Image image);

    boolean isSelected(int at);

    int getSelectedIndex();

    int getSelectedFlags(boolean[] into);

    void setSelectedIndex(int at, boolean selected);

    void setSelectedFlags(boolean[] selected);

    void setFitPolicy(int policy);

    int getFitPolicy();

    void setFont(int at, Font font);

    Font getFont(int at);
}
