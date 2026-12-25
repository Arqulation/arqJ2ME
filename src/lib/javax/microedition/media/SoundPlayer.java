/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.media;

import arq.Events;
import arq.Sound;
import java.util.Vector;
import javax.microedition.media.control.ToneControl;
import javax.microedition.media.control.VolumeControl;

final class SoundPlayer implements Player, Sound.Listener {
    private static final class Told implements Runnable {
        private final SoundPlayer player;
        private final String event;
        private final Object data;

        Told(SoundPlayer player, String event, Object data) {
            this.player = player;
            this.event = event;
            this.data = data;
        }

        public void run() {
            Vector all = player.listeners;
            for (int i = 0; i < all.size(); i++) {
                ((PlayerListener) all.elementAt(i)).playerUpdate(player, event, data);
            }
        }
    }

    private static final class Volume implements VolumeControl {
        private final SoundPlayer player;
        private int level = 100;
        private boolean muted;

        Volume(SoundPlayer player) {
            this.player = player;
        }

        private void set() {
            if (player.sound != null) {
                player.sound.setVolume(muted ? 0 : level);
            }
        }

        public void setMute(boolean mute) {
            if (mute != muted) {
                muted = mute;
                set();
                player.tell(PlayerListener.VOLUME_CHANGED, this);
            }
        }

        public boolean isMuted() {
            return muted;
        }

        public int setLevel(int level) {
            level = level < 0 ? 0 : level > 100 ? 100 : level;
            if (level != this.level) {
                this.level = level;
                set();
                player.tell(PlayerListener.VOLUME_CHANGED, this);
            }
            return level;
        }

        public int getLevel() {
            return level;
        }
    }

    private static final class Tones implements ToneControl {
        private final SoundPlayer player;

        Tones(SoundPlayer player) {
            this.player = player;
        }

        public void setSequence(byte[] sequence) {
            if (player.state >= PREFETCHED) {
                throw new IllegalStateException();
            }
            if (sequence == null) {
                throw new IllegalArgumentException();
            }
            Sound made = Sound.read(sequence, Sound.TONES, player);
            if (made == null) {
                throw new IllegalArgumentException();
            }
            player.sound = made;
            player.volume.set();
        }
    }

    private final byte[] file;       // null for a device
    private final String type;
    private Sound sound;
    private int state = UNREALIZED;
    private int loops = 1;
    private final Vector listeners = new Vector();
    private final Volume volume = new Volume(this);
    private final Tones tones;

    SoundPlayer(byte[] file, String type) {
        this.file = file;
        this.type = type != null ? type : "audio/midi";
        tones = file == null && this.type.equals("audio/x-tone-seq") ? new Tones(this) : null;
    }

    private void tell(String event, Object data) {
        if (!listeners.isEmpty()) {
            Events.add(new Told(this, event, data));
        }
    }

    private void open() {
        if (state == CLOSED) {
            throw new IllegalStateException();
        }
    }

    public synchronized void realize() throws MediaException {
        open();
        if (state == UNREALIZED) {
            if (file != null) {
                sound = Sound.read(file, Sound.ANY, this);
                if (sound == null) {
                    System.out.println("a sound the phone can't play: " + type + ", " + file.length + " bytes");
                    sound = Sound.silence(1000, this);
                }
                volume.set();
            }
            state = REALIZED;
        }
    }

    public synchronized void prefetch() throws MediaException {
        realize();
        if (state == REALIZED) {
            if (sound == null) {
                sound = Sound.silence(1, this);
            }
            state = PREFETCHED;
        }
    }

    public synchronized void start() throws MediaException {
        prefetch();
        if (state == PREFETCHED) {
            if (sound.at() >= sound.length()) {
                sound.seek(0);
            }
            state = STARTED;
            tell(PlayerListener.STARTED, new Long(getMediaTime()));
            sound.start(loops);
        }
    }

    public synchronized void stop() throws MediaException {
        open();
        if (state == STARTED) {
            sound.stop();
            state = PREFETCHED;
            tell(PlayerListener.STOPPED, new Long(getMediaTime()));
        }
    }

    public synchronized void deallocate() {
        open();
        if (state == STARTED) {
            try {
                stop();
            } catch (MediaException e) {
                // (it doesn't)
            }
        }
        if (state == PREFETCHED) {
            state = REALIZED;
        }
    }

    public synchronized void close() {
        if (state != CLOSED) {
            if (sound != null) {
                sound.stop();
            }
            sound = null;
            state = CLOSED;
            tell(PlayerListener.CLOSED, null);
        }
    }

    public void soundEnded(boolean again) {
        synchronized (this) {
            if (state != STARTED) {
                return;
            }
            if (!again) {
                state = PREFETCHED;
                sound.seek(0);
            }
        }
        tell(PlayerListener.END_OF_MEDIA, new Long(getDuration()));
        if (again) {
            tell(PlayerListener.STARTED, new Long(0));
        }
    }

    private void realized() {
        open();
        if (state == UNREALIZED) {
            throw new IllegalStateException();
        }
    }

    public void setTimeBase(TimeBase master) throws MediaException {
        realized();
        if (state == STARTED) {
            throw new IllegalStateException();
        }
        if (master != null && master != Manager.CLOCK) {
            throw new MediaException();
        }
    }

    public TimeBase getTimeBase() {
        realized();
        return Manager.CLOCK;
    }

    public synchronized long setMediaTime(long now) throws MediaException {
        realized();
        if (sound == null) {
            return 0;
        }
        boolean was = state == STARTED;
        if (was) {
            sound.stop();
        }
        sound.seek(now < 0 ? 0 : now / 1000 > 100000000 ? 100000000 : (int) (now / 1000));
        long at = sound.at() * 1000L;
        if (was) {
            sound.start(loops);
        }
        return at;
    }

    public long getMediaTime() {
        open();
        Sound s = sound;
        return s == null ? TIME_UNKNOWN : s.at() * 1000L;
    }

    public int getState() {
        return state;
    }

    public long getDuration() {
        open();
        Sound s = sound;
        return s == null ? TIME_UNKNOWN : s.length() * 1000L;
    }

    public String getContentType() {
        realized();
        return type;
    }

    public void setLoopCount(int count) {
        open();
        if (state == STARTED) {
            throw new IllegalStateException();
        }
        if (count == 0 || count < -1) {
            throw new IllegalArgumentException();
        }
        loops = count;
    }

    public void addPlayerListener(PlayerListener l) {
        open();
        if (l != null) {
            listeners.addElement(l);
        }
    }

    public void removePlayerListener(PlayerListener l) {
        open();
        listeners.removeElement(l);
    }

    public Control[] getControls() {
        realized();
        return tones != null ? new Control[] { volume, tones } : new Control[] { volume };
    }

    public Control getControl(String name) {
        realized();
        if (name == null) {
            throw new IllegalArgumentException();
        }
        if (name.startsWith("javax.microedition.media.control.")) {
            name = name.substring(33);
        }
        return name.equals("VolumeControl") ? volume : name.equals("ToneControl") ? (Control) tones : null;
    }
}
