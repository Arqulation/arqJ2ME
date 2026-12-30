/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package mmpp.media;

import arq.Resource;
import arq.Sound;
import java.io.IOException;

// LG's sounds, on its Korean phones
public class MediaPlayer {
    private Sound sound;
    private boolean loop;
    private int volume = 5;

    public MediaPlayer() {
    }

    private void take(byte[] file) {
        stop();
        sound = Sound.readOrSilence(file);
    }

    public void setMediaLocation(String location) throws IOException {
        take(Resource.whole(location));
    }

    public void setMediaSource(byte[] buffer) {
        setMediaSource(buffer, 0, buffer.length);
    }

    public void setMediaSource(byte[] buffer, int offset, int length) {
        byte[] own = new byte[length];
        System.arraycopy(buffer, offset, own, 0, length);
        take(own);
    }

    public boolean isPlayBackLoop() {
        return loop;
    }

    public void setPlayBackLoop(boolean val) {
        loop = val;
    }

    public String getVolumeLevel() {
        return String.valueOf(volume);
    }

    public void setVolumeLevel(String level) {
        try {
            int v = Integer.parseInt(level.trim());
            volume = v < 0 ? 0 : v > 5 ? 5 : v;
        } catch (NumberFormatException e) {
            return;
        }
        if (sound != null) {
            sound.setVolume(volume * 20);
        }
    }

    public void start() {
        if (sound != null) {
            sound.stop();
            sound.seek(0);
            resume();
        }
    }

    public void stop() {
        if (sound != null) {
            sound.stop();
            sound.seek(0);
        }
    }

    public void pause() {
        if (sound != null) {
            sound.stop();
        }
    }

    public void resume() {
        if (sound != null && !sound.playing()) {
            sound.setVolume(volume * 20);
            sound.start(loop ? -1 : 1);
        }
    }
}
