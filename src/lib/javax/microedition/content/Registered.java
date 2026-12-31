/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

import arq.Phone;

// What a game has said it can do for other programs. There are none, so it's never asked to
final class Registered implements ContentHandlerServer {
    final String name;
    private final String id;
    private final String[] types, suffixes, actions, allowed;
    private final ActionNameMap[] maps;
    private int cancels;

    Registered(String name, String[] types, String[] suffixes, String[] actions, ActionNameMap[] maps, String id, String[] allowed) {
        this.name = name;
        this.types = copy(types);
        this.suffixes = copy(suffixes);
        this.actions = copy(actions);
        this.allowed = copy(allowed);
        this.maps = maps == null ? new ActionNameMap[0] : maps;
        this.id = id == null ? Registry.idOf(name) : id;
    }

    static String[] copy(String[] from) {
        String[] to = new String[from == null ? 0 : from.length];
        for (int i = 0; i < to.length; i++) {
            if (from[i].length() == 0) {
                throw new IllegalArgumentException();
            }
            to[i] = from[i];
        }
        return to;
    }

    static int find(String[] in, String what) {
        for (int i = 0; i < in.length; i++) {
            if (what.equals(in[i])) {
                return i;
            }
        }
        if (what == null) {
            throw new NullPointerException();
        }
        return -1;
    }

    public synchronized Invocation getRequest(boolean wait) {
        int before = cancels;
        while (wait && before == cancels) {
            try {
                wait();
            } catch (InterruptedException e) {
                break;
            }
        }
        return null;
    }

    public synchronized void cancelGetRequest() {
        cancels++;
        notifyAll();
    }

    public boolean finish(Invocation invocation, int status) {
        invocation.getStatus();
        if (status != Invocation.OK && status != Invocation.CANCELLED && status != Invocation.INITIATED) {
            throw new IllegalArgumentException();
        }
        throw new IllegalStateException();   // (none is under way)
    }

    public void setListener(RequestListener listener) {
    }

    public String getAccessAllowed(int index) {
        return allowed[index];
    }

    public int accessAllowedCount() {
        return allowed.length;
    }

    public boolean isAccessAllowed(String id) {
        boolean any = allowed.length == 0 && id.length() >= 0;
        for (int i = 0; i < allowed.length; i++) {
            any |= id.startsWith(allowed[i]);
        }
        return any;
    }

    public String getID() {
        return id;
    }

    public String getType(int index) {
        return types[index];
    }

    public int getTypeCount() {
        return types.length;
    }

    public boolean hasType(String type) {
        return find(types, type) >= 0;
    }

    public String getSuffix(int index) {
        return suffixes[index];
    }

    public int getSuffixCount() {
        return suffixes.length;
    }

    public boolean hasSuffix(String suffix) {
        return find(suffixes, suffix) >= 0;
    }

    public String getAction(int index) {
        return actions[index];
    }

    public int getActionCount() {
        return actions.length;
    }

    public boolean hasAction(String action) {
        return find(actions, action) >= 0;
    }

    public ActionNameMap getActionNameMap() {
        return getActionNameMap(System.getProperty("microedition.locale"));
    }

    public ActionNameMap getActionNameMap(String locale) {
        for (int end = locale.length(); end > 0; end = locale.lastIndexOf('-', end - 1)) {
            for (int i = 0; i < maps.length; i++) {
                if (maps[i].getLocale().equals(locale.substring(0, end))) {
                    return maps[i];
                }
            }
        }
        return null;
    }

    public ActionNameMap getActionNameMap(int index) {
        return maps[index];
    }

    public int getActionNameMapCount() {
        return maps.length;
    }

    public String getAppName() {
        String app = Phone.attribute("MIDlet-Name");
        return app == null ? name : app;
    }

    public String getVersion() {
        return Phone.attribute("MIDlet-Version");
    }

    public String getAuthority() {
        return null;
    }
}
