/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.m3g;

import arq.Render;

public class KeyframeSequence extends Object3D {
    public static final int LINEAR = 176;
    public static final int SLERP = 177;
    public static final int SPLINE = 178;
    public static final int SQUAD = 179;
    public static final int STEP = 180;
    public static final int CONSTANT = 192;
    public static final int LOOP = 193;

    final int parts;
    private final int count;
    private final int way;
    private int[] times;
    private float[] values;
    private int duration;
    private int first;
    private int last;
    private int repeat = CONSTANT;
    private boolean checked;

    public KeyframeSequence(int count, int parts, int way) {
        check(count >= 1 && parts >= 1 && way >= LINEAR && way <= STEP && (way != SLERP && way != SQUAD || parts == 4));
        this.count = count;
        this.parts = parts;
        this.way = way;
        times = new int[count];
        values = new float[count * parts];
        last = count - 1;
    }

    Object3D fresh() {
        KeyframeSequence k = new KeyframeSequence(count, parts, way);
        System.arraycopy(times, 0, k.times, 0, count);
        System.arraycopy(values, 0, k.values, 0, values.length);
        k.duration = duration;
        k.first = first;
        k.last = last;
        k.repeat = repeat;
        return k;
    }

    public int getComponentCount() {
        return parts;
    }

    public int getKeyframeCount() {
        return count;
    }

    public int getInterpolationType() {
        return way;
    }

    public void setKeyframe(int index, int time, float[] value) {
        if (value == null) {
            throw new NullPointerException();
        }
        if (index < 0 || index >= count) {
            throw new IndexOutOfBoundsException();
        }
        check(value.length >= parts && time >= 0);
        times[index] = time;
        System.arraycopy(value, 0, values, index * parts, parts);
        if (way == SLERP || way == SQUAD) {
            int at = index * 4;
            float x = values[at];
            float y = values[at + 1];
            float z = values[at + 2];
            float w = values[at + 3];
            float size = (float) Math.sqrt(x * x + y * y + z * z + w * w);
            if (size > 0) {
                values[at] = x / size;
                values[at + 1] = y / size;
                values[at + 2] = z / size;
                values[at + 3] = w / size;
            } else {
                values[at + 3] = 1;
            }
        }
        checked = false;
    }

    public int getKeyframe(int index, float[] value) {
        if (index < 0 || index >= count) {
            throw new IndexOutOfBoundsException();
        }
        if (value != null) {
            check(value.length >= parts);
            System.arraycopy(values, index * parts, value, 0, parts);
        }
        return times[index];
    }

    public void setValidRange(int first, int last) {
        if (first < 0 || first >= count || last < 0 || last >= count) {
            throw new IndexOutOfBoundsException();
        }
        this.first = first;
        this.last = last;
        checked = false;
    }

    public int getValidRangeFirst() {
        return first;
    }

    public int getValidRangeLast() {
        return last;
    }

    public void setDuration(int duration) {
        check(duration > 0);
        this.duration = duration;
        checked = false;
    }

    public int getDuration() {
        return duration;
    }

    public void setRepeatMode(int mode) {
        check(mode == CONSTANT || mode == LOOP);
        repeat = mode;
    }

    public int getRepeatMode() {
        return repeat;
    }

    // Which keyframe is n after the first, round and round
    private int index(int n, int valid) {
        n = (n + valid) % valid + first;
        return n < count ? n : n - count;
    }

    private int time(int n, int valid) {
        return times[index(n, valid)] + (n < 0 ? -duration : n >= valid ? duration : 0);
    }

    private void addKey(int n, int valid, float weight, float[] to) {
        int at = index(n, valid) * parts;
        for (int i = 0; i < parts; i++) {
            to[i] += weight * values[at + i];
        }
    }

    // Its value at a time, times weight, added to what's in to
    void sample(float t, float weight, float[] to) {
        int valid = last >= first ? last - first + 1 : count - first + last + 1;
        if (!checked) {
            for (int i = 1; i < valid; i++) {
                if (time(i, valid) < time(i - 1, valid)) {
                    throw new IllegalStateException();
                }
            }
            if (duration <= 0 || time(valid - 1, valid) > duration) {
                throw new IllegalStateException();
            }
            checked = true;
        }
        boolean loop = repeat == LOOP;
        if (loop) {
            t -= (float) Math.floor(t / duration) * duration;
        } else if (t < time(0, valid)) {
            addKey(0, valid, weight, to);
            return;
        } else if (t >= time(valid - 1, valid)) {
            addKey(valid - 1, valid, weight, to);
            return;
        }
        // The last keyframe that isn't after it, -1 for the last of the loop before
        int low = -1;
        for (int high = valid; high - low > 1;) {
            int middle = low + high >> 1;
            if (time(middle, valid) <= t) {
                low = middle;
            } else {
                high = middle;
            }
        }
        int from = time(low, valid);
        int length = time(low + 1, valid) - from;
        float s = length > 0 ? (t - from) / length : 0;
        if (way == STEP || valid == 1) {
            addKey(low, valid, weight, to);
        } else if (way == LINEAR) {
            addKey(low, valid, weight * (1 - s), to);
            addKey(low + 1, valid, weight * s, to);
        } else if (way == SLERP) {
            float[] q = new float[4];
            Render.slerp(q, values, index(low, valid) * 4, index(low + 1, valid) * 4, s);
            for (int i = 0; i < 4; i++) {
                to[i] += weight * q[i];
            }
        } else {
            // How the tangents at both ends are scaled for keyframes that aren't evenly spaced: none at a sequence's ends
            float scaleA = 0;
            float scaleB = 0;
            if (loop || low > 0) {
                int span = from + length - before(low, valid);
                scaleA = span > 0 ? 2f * length / span : 0;
            }
            if (loop || low + 2 < valid) {
                int span = after(low + 1, valid) - from;
                scaleB = span > 0 ? 2f * length / span : 0;
            }
            if (way == SQUAD) {
                float[] q = new float[4];
                Render.squad(q, values, index(low - 1, valid) * 4, index(low, valid) * 4, index(low + 1, valid) * 4, index(low + 2, valid) * 4, s, scaleA,
                    scaleB);
                for (int i = 0; i < 4; i++) {
                    to[i] += weight * q[i];
                }
                return;
            }
            float s2 = s * s;
            float s3 = s2 * s;
            float outward = weight * (s3 - 2 * s2 + s) * scaleA / 2;
            float inward = weight * (s3 - s2) * scaleB / 2;
            addKey(low, valid, weight * (2 * s3 - 3 * s2 + 1) - inward, to);
            addKey(low + 1, valid, weight * (3 * s2 - 2 * s3) + outward, to);
            addKey(low - 1, valid, -outward, to);
            addKey(low + 2, valid, inward, to);
        }
    }

    // The times next to a keyframe's, when that may be two loops away
    private int before(int n, int valid) {
        return n >= 0 ? time(n - 1, valid) : time(n - 1 + valid, valid) - duration;
    }

    private int after(int n, int valid) {
        return n < valid ? time(n + 1, valid) : time(n + 1 - valid, valid) + duration;
    }
}
