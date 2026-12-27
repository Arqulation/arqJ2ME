/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

// What System.getProperty knows about the phone
public final class Properties {
    private static final String[] VALUES = {
        "microedition.configuration", "CLDC-1.1",
        "microedition.profiles", "MIDP-2.0",
        "microedition.platform", "arqJ2ME/1.0 (Java phone)",   // (as long as phones' own, as games cut parts out of it)
        "microedition.locale", "en-US",
        "microedition.encoding", "ISO-8859-1",
        "microedition.media.version", "1.1",
        "microedition.m3g.version", "1.1",
        "microedition.io.file.FileConnection.version", "1.0",
        "file.separator", "/",
        "supports.mixing", "true",
        "supports.audio.capture", "false",
        "supports.video.capture", "false",
        "supports.recording", "false",
    };

    private Properties() {
    }

    public static String get(String key) {
        if (key.equals("microedition.sensor.version")) {
            return Phone.tilt(null) ? "1.2" : null;
        }
        if (key.equals("microedition.platform")) {
            String wanted = Phone.attribute("Nokia-Platform");
            if (wanted != null) {
                return platform(wanted);
            }
        }
        return value(key);
    }

    // The phone a game says it's for, as some of Nokia's stop on any other: names with * and ?, and @ between them
    private static String platform(String wanted) {
        String first = null;
        for (int at = 0; at <= wanted.length();) {
            int end = wanted.indexOf('@', at);
            end = end < 0 ? wanted.length() : end;
            String name = wanted.substring(at, end).trim();
            if (name.equals("*")) {
                return value("microedition.platform");
            }
            first = first == null && name.length() > 0 ? name : first;
            at = end + 1;
        }
        if (first == null) {
            return value("microedition.platform");
        }
        StringBuffer phone = new StringBuffer();
        for (int i = 0; i < first.length(); i++) {
            char c = first.charAt(i);
            if (c == '*') {
                phone.append(i > 0 && Character.isDigit(first.charAt(i - 1)) ? "0" : "6300");
                phone.append(i == first.length() - 1 ? "/1.0 (Java phone)" : "");
            } else {
                phone.append(c == '?' ? '0' : c);
            }
        }
        return phone.toString();
    }

    private static String value(String key) {
        for (int i = 0; i < VALUES.length; i += 2) {
            if (VALUES[i].equals(key)) {
                return VALUES[i + 1];
            }
        }
        return null;
    }
}
