/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

public abstract class Object3D {
    int userID;
    Object userObject;
    private AnimationTrack[] tracks;
    private int trackCount;

    Object3D() {
    }

    static int add(Object3D[] to, int at, Object3D o) {
        if (o == null) {
            return at;
        }
        if (to != null) {
            to[at] = o;
        }
        return at + 1;
    }

    // Those it refers to, from to[at] on; returns where the next goes. The tracks are first.
    int references(Object3D[] to, int at) {
        for (int i = 0; i < trackCount; i++) {
            at = add(to, at, tracks[i]);
        }
        return at;
    }

    boolean animates(int property) {
        return false;
    }

    void animated(int property, float[] v) {
    }

    // One of the same class, as it is made
    abstract Object3D fresh();

    Object3D copy() {
        Object3D o = fresh();
        o.userID = userID;
        o.userObject = userObject;
        if (trackCount > 0) {
            o.tracks = new AnimationTrack[trackCount];
            System.arraycopy(tracks, 0, o.tracks, 0, trackCount);
            o.trackCount = trackCount;
        }
        return o;
    }

    public final Object3D duplicate() {
        Object3D o = copy();
        if (this instanceof Node) {
            ((Node) this).twinned();
            ((Node) this).untwin();
        }
        return o;
    }

    public final int animate(int time) {
        int valid = Integer.MAX_VALUE;
        for (int i = 0; i < trackCount; i++) {
            int property = tracks[i].property;
            boolean first = true;
            for (int j = 0; j < i && first; j++) {
                first = tracks[j].property != property;
            }
            if (!first) {
                continue;
            }
            float[] v = null;
            for (int j = i; j < trackCount; j++) {
                AnimationTrack t = tracks[j];
                if (t.property != property || t.controller == null) {
                    continue;
                }
                valid = Math.min(valid, t.controller.valid(time));
                if (t.controller.active(time)) {
                    if (v == null) {
                        v = new float[t.sequence.parts];
                    }
                    if (t.controller.weight != 0) {
                        t.sequence.sample(t.controller.getPosition(time), t.controller.weight, v);
                    }
                }
            }
            if (v != null) {
                animated(property, v);
            }
        }
        int count = references(null, 0);
        if (count > trackCount) {
            Object3D[] all = new Object3D[count];
            references(all, 0);
            for (int i = trackCount; i < count; i++) {
                valid = Math.min(valid, all[i].animate(time));
            }
        }
        return valid;
    }

    public Object3D find(int id) {
        if (userID == id) {
            return this;
        }
        int count = references(null, 0);
        if (count == 0) {
            return null;
        }
        Object3D[] all = new Object3D[count];
        references(all, 0);
        for (int i = 0; i < count; i++) {
            Object3D found = all[i].find(id);
            if (found != null) {
                return found;
            }
        }
        return null;
    }

    public int getReferences(Object3D[] to) {
        int count = references(null, 0);
        if (to != null) {
            if (to.length < count) {
                throw new IllegalArgumentException();
            }
            references(to, 0);
        }
        return count;
    }

    public void setUserID(int id) {
        userID = id;
    }

    public int getUserID() {
        return userID;
    }

    public void setUserObject(Object o) {
        userObject = o;
    }

    public Object getUserObject() {
        return userObject;
    }

    public void addAnimationTrack(AnimationTrack track) {
        if (!animates(track.property)) {
            throw new IllegalArgumentException();
        }
        for (int i = 0; i < trackCount; i++) {
            if (tracks[i] == track || tracks[i].property == track.property && tracks[i].sequence.parts != track.sequence.parts) {
                throw new IllegalArgumentException();
            }
        }
        if (tracks == null || trackCount == tracks.length) {
            AnimationTrack[] more = new AnimationTrack[trackCount + 2];
            if (trackCount > 0) {
                System.arraycopy(tracks, 0, more, 0, trackCount);
            }
            tracks = more;
        }
        tracks[trackCount++] = track;
    }

    public AnimationTrack getAnimationTrack(int index) {
        if (index < 0 || index >= trackCount) {
            throw new IndexOutOfBoundsException();
        }
        return tracks[index];
    }

    public void removeAnimationTrack(AnimationTrack track) {
        for (int i = 0; i < trackCount; i++) {
            if (tracks[i] == track) {
                System.arraycopy(tracks, i + 1, tracks, i, --trackCount - i);
                tracks[trackCount] = null;
                return;
            }
        }
    }

    public int getAnimationTrackCount() {
        return trackCount;
    }

    static void check(boolean good) {
        if (!good) {
            throw new IllegalArgumentException();
        }
    }

    static float clamp(float v, float low, float high) {
        return v > low ? v < high ? v : high : low;
    }

    static int round(float v) {
        return (int) Math.floor(v + 0.5f);
    }

    // Three numbers from 0 to 1 as 0xRRGGBB, over what alpha argb has
    static int color(float[] v, int argb) {
        return argb & 0xFF000000 | round(clamp(v[0], 0, 1) * 255) << 16 | round(clamp(v[1], 0, 1) * 255) << 8 | round(clamp(v[2], 0, 1) * 255);
    }

    static int alpha(float v, int argb) {
        return argb & 0xFFFFFF | round(clamp(v, 0, 1) * 255) << 24;
    }
}
