/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media;

import arq.Resource;
import arq.Sound;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;

public final class Manager {
    public static final String TONE_DEVICE_LOCATOR = "device://tone";
    public static final String MIDI_DEVICE_LOCATOR = "device://midi";

    private static final class Clock implements TimeBase {
        public long getTime() {
            return System.currentTimeMillis() * 1000;
        }
    }

    static final TimeBase CLOCK = new Clock();

    private Manager() {
    }

    public static String[] getSupportedContentTypes(String protocol) {
        if (protocol != null && protocol.equals("device")) {
            return new String[] { "audio/x-tone-seq" };
        }
        return new String[] { "audio/midi", "audio/mid", "audio/x-midi", "audio/sp-midi", "audio/x-tone-seq", "audio/x-wav", "audio/wav", "audio/amr", "audio/mpeg", "audio/mp3", "audio/aac", "audio/mp4", "audio/m4a", "audio/imelody", "audio/x-imelody", "application/vnd.smaf", "audio/mmf" };
    }

    public static String[] getSupportedProtocols(String type) {
        return new String[] { "device" };
    }

    public static Player createPlayer(String locator) throws IOException, MediaException {
        if (locator == null) {
            throw new IllegalArgumentException();
        }
        if (locator.equals(TONE_DEVICE_LOCATOR) || locator.equals(MIDI_DEVICE_LOCATOR)) {
            return new SoundPlayer(null, locator.equals(TONE_DEVICE_LOCATOR) ? "audio/x-tone-seq" : "audio/midi");
        }
        // (some phones took a file's bare path)
        boolean bare = locator.indexOf(':') < 0;
        if (bare || locator.startsWith("resource:")) {
            String name = bare ? locator : locator.substring(9);
            while (name.startsWith("/")) {
                name = name.substring(1);
            }
            InputStream in = Resource.open(name);
            if (in == null) {
                if (bare) {
                    throw new MediaException(locator);
                }
                throw new IOException(locator);
            }
            return createPlayer(in, null);
        }
        throw new MediaException(locator);
    }

    public static Player createPlayer(InputStream in, String type) throws IOException, MediaException {
        if (in == null) {
            throw new IllegalArgumentException();
        }
        ByteArrayOutputStream all = new ByteArrayOutputStream(in.available() + 32);
        byte[] some = new byte[1024];
        for (int n = in.read(some); n > 0; n = in.read(some)) {
            all.write(some, 0, n);
        }
        return new SoundPlayer(all.toByteArray(), type);
    }

    public static TimeBase getSystemTimeBase() {
        return CLOCK;
    }

    public static void playTone(int note, int duration, int volume) throws MediaException {
        if (note < 0 || note > 127 || duration <= 0) {
            throw new IllegalArgumentException();
        }
        volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
        Sound tone = Sound.tone(Sound.hz(note), duration > 600000 ? 600000 : duration, null);
        tone.setVolume(volume);
        tone.start(1);
    }
}
