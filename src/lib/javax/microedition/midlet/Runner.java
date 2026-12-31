/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.midlet;

import arq.Phone;
import java.util.Vector;
import javax.microedition.lcdui.Shell;

// Starts the game: what the machine runs first
final class Runner extends Thread implements Shell.Starter {
    private Runner() {
    }

    // "name, icon, class": one of them, trimmed
    private static String part(String text, int n) {
        for (; n > 0 && text != null; n--) {
            int comma = text.indexOf(',');
            text = comma < 0 ? null : text.substring(comma + 1);
        }
        if (text == null) {
            return "";
        }
        int comma = text.indexOf(',');
        return (comma < 0 ? text : text.substring(0, comma)).trim();
    }

    private String wanted;

    public void run() {
        try {
            Shell.starting(true);
            MIDlet game = (MIDlet) Class.forName(wanted).newInstance();
            game.startApp();
            Shell.starting(false);
        } catch (Throwable e) {
            Shell.starting(false);
            e.printStackTrace();
            Shell.trouble(wanted + "\n" + e);
        }
    }

    public void start(String name) {
        wanted = name;
        start();
    }

    private static boolean isClass(String name) {
        return name.length() > 0 && Runner.class.getResourceAsStream("/" + name.replace('.', '/') + ".class") != null;
    }

    public static void main(String[] arguments) {
        Vector names = new Vector();
        Vector classes = new Vector();
        for (int i = 1; i < 100; i++) {
            String line = Phone.attribute("MIDlet-" + i);
            if (line == null) {
                break;
            }
            String start = part(line, 2).replace('/', '.');   // (one has it as in a class file)
            if (start.length() == 0 && isClass(part(line, 1))) {
                start = part(line, 1);   // (one lacks the comma after its name)
            }
            if (start.length() > 0) {
                names.addElement(part(line, 0));
                classes.addElement(start);
            }
        }
        Shell.run(new Runner(), names, classes);
    }
}
