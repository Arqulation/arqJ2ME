/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

import arq.Phone;
import java.util.Vector;

// The other programs that can open things for a game: a phone with none, but what the game registers itself is kept
public class Registry {
    private static final Vector all = new Vector();

    private final String name;
    private int cancels;

    private Registry(String name) {
        this.name = name;
    }

    static String idOf(String name) {
        return Phone.attribute("MIDlet-Vendor") + "-" + Phone.attribute("MIDlet-Name") + "-" + name;
    }

    private static Registered of(String name) {
        for (int i = 0; i < all.size(); i++) {
            Registered r = (Registered) all.elementAt(i);
            if (r.name.equals(name)) {
                return r;
            }
        }
        return null;
    }

    private static ContentHandlerException none() {
        return new ContentHandlerException("no such handler", ContentHandlerException.NO_REGISTERED_HANDLER);
    }

    public static Registry getRegistry(String name) {
        if (name == null) {
            throw new NullPointerException();
        }
        return new Registry(name);
    }

    public static ContentHandlerServer getServer(String name) throws ContentHandlerException {
        if (name == null) {
            throw new NullPointerException();
        }
        Registered r = of(name);
        for (int i = 1; r == null; i++) {   // (or its manifest does: class, types, suffixes, actions and locales, with commas between them)
            String line = Phone.attribute("MicroEdition-Handler-" + i);
            if (line == null) {
                throw none();
            }
            int comma = line.indexOf(',');
            if ((comma < 0 ? line : line.substring(0, comma)).trim().equals(name)) {
                r = new Registered(name, null, null, null, null, Phone.attribute("MicroEdition-Handler-" + i + "-ID"), null);
                all.addElement(r);
            }
        }
        return r;
    }

    public ContentHandlerServer register(String name, String[] types, String[] suffixes, String[] actions, ActionNameMap[] maps, String id,
            String[] allowed) throws ClassNotFoundException, ContentHandlerException {
        Class.forName(name);
        if (id != null && id.length() == 0) {
            throw new IllegalArgumentException();
        }
        Registered r = new Registered(name, types, suffixes, actions, maps, id, allowed);
        unregister(name);
        all.addElement(r);
        return r;
    }

    public boolean unregister(String name) {
        if (name == null) {
            throw new NullPointerException();
        }
        return all.removeElement(of(name));
    }

    public String[] getTypes() {
        return new String[0];
    }

    public String[] getIDs() {
        return new String[0];
    }

    public String[] getActions() {
        return new String[0];
    }

    public String[] getSuffixes() {
        return new String[0];
    }

    private static ContentHandler[] nothing(String asked) {
        if (asked == null) {
            throw new NullPointerException();
        }
        return new ContentHandler[0];
    }

    public ContentHandler[] forType(String type) {
        return nothing(type);
    }

    public ContentHandler[] forAction(String action) {
        return nothing(action);
    }

    public ContentHandler[] forSuffix(String suffix) {
        return nothing(suffix);
    }

    public ContentHandler forID(String id, boolean exact) {
        nothing(id);
        return null;
    }

    public ContentHandler[] findHandler(Invocation invocation) throws ContentHandlerException {
        invocation.check();
        throw none();
    }

    public boolean invoke(Invocation invocation, Invocation previous) throws ContentHandlerException {
        invocation.check();
        throw none();
    }

    public boolean invoke(Invocation invocation) throws ContentHandlerException {
        return invoke(invocation, null);
    }

    public boolean reinvoke(Invocation invocation) throws ContentHandlerException {
        invocation.getStatus();
        throw new IllegalStateException();   // (none is under way)
    }

    public synchronized Invocation getResponse(boolean wait) {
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

    public synchronized void cancelGetResponse() {
        cancels++;
        notifyAll();
    }

    public void setListener(ResponseListener listener) {
    }

    public String getID() {
        Registered r = of(name);
        return r == null ? idOf(name) : r.getID();
    }
}
