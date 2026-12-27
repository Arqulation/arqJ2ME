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
        for (int i = 0; i < VALUES.length; i += 2) {
            if (VALUES[i].equals(key)) {
                return VALUES[i + 1];
            }
        }
        return null;
    }
}
