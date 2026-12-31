/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

public final class ActionNameMap {
    private final String[] actions, names;
    private final String locale;

    public ActionNameMap(String[] actions, String[] names, String locale) {
        if (locale == null) {
            throw new NullPointerException();
        }
        if (actions.length != names.length || actions.length == 0) {
            throw new IllegalArgumentException();
        }
        for (int i = 0; i < actions.length; i++) {
            if (actions[i].length() == 0 || names[i].length() == 0 || Registered.find(actions, actions[i]) != i) {
                throw new IllegalArgumentException();
            }
        }
        this.actions = Registered.copy(actions);
        this.names = Registered.copy(names);
        this.locale = locale;
    }

    public String getActionName(String action) {
        int i = Registered.find(actions, action);
        return i < 0 ? null : names[i];
    }

    public String getAction(String name) {
        int i = Registered.find(names, name);
        return i < 0 ? null : actions[i];
    }

    public String getLocale() {
        return locale;
    }

    public int size() {
        return actions.length;
    }

    public String getAction(int index) {
        return actions[index];
    }

    public String getActionName(int index) {
        return names[index];
    }
}
