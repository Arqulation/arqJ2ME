/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

public interface ContentHandler {
    String ACTION_OPEN = "open", ACTION_EDIT = "edit", ACTION_SEND = "send", ACTION_SAVE = "save", ACTION_EXECUTE = "execute", ACTION_SELECT = "select",
        ACTION_INSTALL = "install", ACTION_PRINT = "print", ACTION_NEW = "new", ACTION_STOP = "stop", UNIVERSAL_TYPE = "*";

    String getID();

    String getType(int index);

    int getTypeCount();

    boolean hasType(String type);

    String getSuffix(int index);

    int getSuffixCount();

    boolean hasSuffix(String suffix);

    String getAction(int index);

    int getActionCount();

    boolean hasAction(String action);

    ActionNameMap getActionNameMap();

    ActionNameMap getActionNameMap(String locale);

    ActionNameMap getActionNameMap(int index);

    int getActionNameMapCount();

    String getAppName();

    String getVersion();

    String getAuthority();
}
