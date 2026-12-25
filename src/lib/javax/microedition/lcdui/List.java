/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import arq.Phone;
import java.util.Vector;

public class List extends Screen implements Choice {
    public static final Command SELECT_COMMAND = new Command("", Command.SCREEN, 0);

    private final int type;
    private final ChoiceGroup group;
    private Command select = SELECT_COMMAND;

    public List(String title, int listType) {
        type = listType;
        group = new ChoiceGroup(null, listType, true);
        group.list = this;
        setTitle(title);
    }

    public List(String title, int listType, String[] texts, Image[] images) {
        this(title, listType);
        group.appendAll(texts, images);
    }

    public int size() {
        return group.size();
    }

    public String getString(int at) {
        return group.getString(at);
    }

    public Image getImage(int at) {
        return group.getImage(at);
    }

    public int append(String text, Image image) {
        return group.append(text, image);
    }

    public void insert(int at, String text, Image image) {
        group.insert(at, text, image);
    }

    public void delete(int at) {
        group.delete(at);
    }

    public void deleteAll() {
        group.deleteAll();
    }

    public void set(int at, String text, Image image) {
        group.set(at, text, image);
    }

    public boolean isSelected(int at) {
        return group.isSelected(at);
    }

    public int getSelectedIndex() {
        return group.getSelectedIndex();
    }

    public int getSelectedFlags(boolean[] into) {
        return group.getSelectedFlags(into);
    }

    public void setSelectedIndex(int at, boolean selected) {
        group.setSelectedIndex(at, selected);
        show();
    }

    public void setSelectedFlags(boolean[] selected) {
        group.setSelectedFlags(selected);
    }

    public void setFitPolicy(int policy) {
        group.setFitPolicy(policy);
    }

    public int getFitPolicy() {
        return group.getFitPolicy();
    }

    public void setFont(int at, Font font) {
        group.setFont(at, font);
    }

    public Font getFont(int at) {
        return group.getFont(at);
    }

    public void setSelectCommand(Command c) {
        if (type == IMPLICIT) {
            select = c;
            if (c != null && c != SELECT_COMMAND) {
                addCommand(c);
            }
        }
    }

    public void removeCommand(Command c) {
        select = select == c ? null : select;
        super.removeCommand(c);
    }

    // --- On the screen

    private void show() {
        group.w = getWidth() - 4;
        reveal(group.focusY(), group.focusHeight());
        changed();
    }

    int contentHeight() {
        return group.contentHeight(getWidth() - 4);
    }

    void appear() {
        show();
    }

    void paintScreen(Graphics g, int width) {
        group.w = width;
        group.paintItem(g, width, contentHeight(), true);
    }

    private void choose() {
        if (type != IMPLICIT) {
            group.pick();
        } else if (select != null && group.size() > 0) {
            act(select);
        }
    }

    void keyDown(int key, boolean repeated) {
        if (key == Phone.UP || key == Phone.DOWN) {
            group.step(key == Phone.DOWN, !repeated);
            show();
        } else if (key == Phone.FIRE && !repeated) {
            choose();
        }
    }

    void tapped(int x, int y) {
        int n = group.entryAt(y, getWidth() - 4);
        if (n >= 0) {
            group.at = n;
            changed();
            choose();
        }
    }
}
