/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import javax.microedition.sensor.ChannelInfo;
import javax.microedition.sensor.Data;

// What one axis measured
final class TiltData implements Data {
    private final ChannelInfo channel;
    private final int[] values;
    private final long[] times;       // null for what wasn't asked for
    private final boolean uncertain, valid;

    TiltData(ChannelInfo channel, int[] values, long[] times, boolean uncertain, boolean valid) {
        this.channel = channel;
        this.values = values;
        this.times = times;
        this.uncertain = uncertain;
        this.valid = valid;
    }

    public ChannelInfo getChannelInfo() {
        return channel;
    }

    // (An exception by the book, but some games read these whatever the type is, in metres)
    public double[] getDoubleValues() {
        double[] all = new double[values.length];
        for (int i = 0; i < all.length; i++) {
            all[i] = values[i] / 100.0;
        }
        return all;
    }

    public int[] getIntValues() {
        int[] all = new int[values.length];
        System.arraycopy(values, 0, all, 0, all.length);
        return all;
    }

    public Object[] getObjectValues() {
        throw new IllegalStateException();
    }

    private void check(int index, boolean asked) {
        if (!asked) {
            throw new IllegalStateException();
        }
        if (index < 0 || index >= values.length) {
            throw new IndexOutOfBoundsException();
        }
    }

    public long getTimestamp(int index) {
        check(index, times != null);
        return times[index];
    }

    public float getUncertainty(int index) {
        check(index, uncertain);
        return 0;
    }

    public boolean isValid(int index) {
        check(index, valid);
        return true;
    }
}
