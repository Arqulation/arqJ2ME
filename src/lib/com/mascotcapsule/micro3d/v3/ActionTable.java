/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.mascotcapsule.micro3d.v3;

import java.io.IOException;

// How a model's bones move: for each action and bone what kind of movement it is, and where its numbers are.
// The layout was worked out from the files games have.
public class ActionTable {
    private static final int VERSION = 5;
    private static final int NO_PATTERNS = 4;      // the version before is the same without them

    byte[] data;               // null once it's been thrown away
    private int actions;
    int bones;
    private int[] frames;
    private int[] at;          // each action's bones, and after them its patterns

    public ActionTable(byte[] b) {
        if (b == null) {
            throw new NullPointerException();
        }
        try {
            load(b);
        } catch (ArrayIndexOutOfBoundsException e) {
            throw Bits.bad(b);
        }
    }

    public ActionTable(String name) throws IOException {
        this(Bits.read(name));
    }

    private void load(byte[] b) {
        Bits in = new Bits(b, 4);
        if (b[0] != 'M' || b[1] != 'T' || (b[2] != VERSION && b[2] != NO_PATTERNS)) {
            throw Bits.bad(b);
        }
        data = b;
        actions = in.half();
        bones = in.half();
        in.at += 20;           // how many of each kind, and how long it all is
        if (actions > b.length / (bones + 2)) {
            throw Bits.bad(b);
        }
        frames = new int[actions];
        at = new int[actions * (bones + 1)];
        for (int i = 0, n = 0; i < actions; i++) {
            frames[i] = in.half();
            for (int k = 0; k < bones; k++) {
                at[n++] = in.at;
                switch (b[in.at++]) {
                case 0:
                    in.at += 24;
                    break;
                case 1:
                    break;
                case 2:
                    keys(in, 8);
                    keys(in, 8);
                    keys(in, 8);
                    keys(in, 4);
                    break;
                case 3:
                    in.at += 6;
                    keys(in, 8);
                    in.at += 2;
                    break;
                case 4:
                    keys(in, 8);
                    keys(in, 4);
                    break;
                case 5:
                    keys(in, 8);
                    break;
                case 6:
                    keys(in, 8);
                    keys(in, 8);
                    keys(in, 4);
                    break;
                default:
                    throw Bits.bad(b);
                }
            }
            at[n++] = in.at;
            if (b[2] == VERSION) {
                keys(in, 6);
            }
        }
        if (in.at > b.length) {
            throw Bits.bad(b);
        }
    }

    private static void keys(Bits in, int size) {
        int n = in.half();
        in.at += n * size;
    }

    public final void dispose() {
        data = null;
    }

    public final int getNumAction() {
        return actions;
    }

    public final int getNumActions() {
        return actions;
    }

    public final int getNumFrame(int idx) {
        return getNumFrames(idx);
    }

    // In parts of a frame, 65536 to one
    public final int getNumFrames(int idx) {
        check(idx);
        return frames[idx] << 16;
    }

    final void check(int action) {
        if (action < 0 || action >= actions) {
            throw new IllegalArgumentException();
        }
    }

    private int half(int p) {
        return data[p] & 255 | data[p + 1] << 8;
    }

    // Between the keys before and after a frame: a frame's number and then some values each. Gives where the next list is.
    private int between(int p, int values, float frame, float[] to, float scale) {
        int n = half(p) & 0xFFFF;
        int size = 2 + values * 2;
        p += 2;
        int end = p + n * size;
        if (n == 0) {
            return end;
        }
        int k = p;
        while (k + size < end && (half(k + size) & 0xFFFF) <= frame) {
            k += size;
        }
        int next = k + size < end ? k + size : k;
        float first = half(k) & 0xFFFF;
        float length = (half(next) & 0xFFFF) - first;
        float s = length > 0 && frame > first ? (frame - first) / length : 0;
        for (int i = 1; i <= values; i++) {
            float a = half(k + i * 2);
            to[i - 1] = (a + (half(next + i * 2) - a) * s) * scale;
        }
        return end;
    }

    // A bone's own movement, 16 fractions a row after another
    final void move(int action, int bone, int time, float[] m) {
        int p = at[action * (bones + 1) + bone];
        int kind = data[p++];
        float frame = Math.max(time, 0) / 65536f;
        for (int i = 0; i < 16; i++) {
            m[i] = i % 5 == 0 ? 1 : 0;
        }
        if (kind == 0) {
            for (int i = 0; i < 12; i++) {
                m[i] = half(p + i * 2) / ((i & 3) == 3 ? 1f : 4096f);
            }
            return;
        }
        if (kind == 1) {
            return;
        }
        float[] place = new float[3];
        float[] size = { 1, 1, 1 };
        float[] way = { 0, 0, 1 };
        float[] roll = new float[1];
        if (kind == 2 || kind == 6) {
            p = between(p, 3, frame, place, 1);
        } else if (kind == 3) {
            for (int i = 0; i < 3; i++) {
                place[i] = half(p + i * 2);
            }
            p += 6;
        }
        if (kind == 2) {
            p = between(p, 3, frame, size, 1 / 4096f);
        }
        p = between(p, 3, frame, way, 1);
        if (kind == 3) {
            roll[0] = half(p);
        } else if (kind != 5) {
            between(p, 1, frame, roll, 1);
        }
        turn(way, roll[0], m);
        for (int r = 0; r < 3; r++) {
            for (int c = 0; c < 3; c++) {
                m[r * 4 + c] *= size[c];
            }
            m[r * 4 + 3] = place[r];
        }
    }

    // A roll about z, 4096 to a turn, and then the shortest turn that takes z to the way given
    private static void turn(float[] way, float roll, float[] m) {
        float length = (float) Math.sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        float x = length > 0 ? way[0] / length : 0;
        float y = length > 0 ? way[1] / length : 0;
        float z = length > 0 ? way[2] / length : 1;
        float a = 1;
        float b = 0;
        float d = -1;
        if (z > -0.9999f) {
            float k = 1 / (1 + z);
            a = 1 - x * x * k;
            b = -x * y * k;
            d = 1 - y * y * k;
        }
        double angle = roll * (Math.PI / 2048);
        float s = (float) Math.sin(angle);
        float c = (float) Math.cos(angle);
        m[0] = a * c + b * s;
        m[1] = b * c - a * s;
        m[2] = x;
        m[4] = b * c + d * s;
        m[5] = d * c - b * s;
        m[6] = y;
        m[8] = -x * c - y * s;
        m[9] = x * s - y * c;
        m[10] = z;
    }

    // Which patterns are to be seen at a frame, or -1 when it doesn't say
    final int pattern(int action, int time) {
        if (data[2] != VERSION) {
            return -1;
        }
        int p = at[action * (bones + 1) + bones];
        int n = half(p) & 0xFFFF;
        int found = -1;
        for (p += 2; n > 0 && (half(p) & 0xFFFF) <= Math.max(time, 0) >> 16; n--, p += 6) {
            found = half(p + 2) & 0xFFFF | half(p + 4) << 16;
        }
        return found;
    }
}
