/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.lcdui;

import java.util.Vector;

// The phone's own part: which game to start when there are several, and what's shown when one can't go on.
// Not MIDP's; public for Runner.
public final class Shell implements CommandListener {
    public interface Starter {
        void start(String name);
    }

    private final Starter starter;
    private final Vector classes;
    private final List list;

    private Shell(Starter starter, Vector names, Vector classes) {
        this.starter = starter;
        this.classes = classes;
        list = new List("Games", Choice.IMPLICIT);
        for (int i = 0; i < names.size(); i++) {
            list.append((String) names.elementAt(i), null);
        }
        list.setCommandListener(this);
        Display.PHONE.setCurrent(list);
    }

    public void commandAction(Command c, Displayable d) {
        list.setCommandListener(null);
        starter.start((String) classes.elementAt(list.getSelectedIndex()));
    }

    // This thread is the one for events from here on
    public static void run(Starter starter, Vector names, Vector classes) {
        if (classes.isEmpty()) {
            trouble("There's no game in this file.");
        } else if (classes.size() == 1) {
            starter.start((String) classes.elementAt(0));
        } else {
            new Shell(starter, names, classes);
        }
        Display.PHONE.loop();
    }

    // The game's startApp begins, or has ended
    public static void starting(boolean yes) {
        Display.PHONE.starting(yes);
    }

    public static void trouble(String text) {
        Alert a = new Alert("Can't go on", text, null, AlertType.ERROR);
        a.setTimeout(Alert.FOREVER);
        Display.PHONE.setCurrent(a, new Form(""));
    }
}
