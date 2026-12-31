/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import javax.microedition.sensor.ChannelInfo;
import javax.microedition.sensor.SensorInfo;

// The phone's sensor for how it's tilted: along the screen to the right, up it, and out of it, in hundredths of a
// metre per second squared (whole numbers, which some games take without asking). Listed after it is the same one again
// with fractions of metres, for a game that asks for any kind of context: one looks for that and never stops without it.
// Another asks for the user's, and ends when there's one that isn't in whole numbers
public final class Tilt implements SensorInfo {
    static final int LARGEST_BUFFER = 256;
    static final int EVERY = 25;   // ms between two samples

    private static final String URL = "sensor:acceleration;contextType=user;model=", WHOLE = "arqJ2ME", FRACTIONS = "arqJ2ME-fractions";
    private static final String[] NAMES = { PROP_MAX_RATE };
    private static Tilt whole, fractions;

    final TiltChannel[] channels;
    private final String model;

    private Tilt(String model) {
        this.model = model;
        boolean parts = model == FRACTIONS;
        channels = new TiltChannel[] { new TiltChannel("axis_x", parts), new TiltChannel("axis_y", parts), new TiltChannel("axis_z", parts) };
    }

    private static synchronized SensorInfo[] get() {
        if (whole == null) {
            whole = new Tilt(WHOLE);
            fractions = new Tilt(FRACTIONS);
        }
        return new SensorInfo[] { whole, fractions };
    }

    // Those that fit what's asked for (null for anything), or none
    public static SensorInfo[] find(String quantity, String contextType) {
        if (contextType != null && !contextType.equals(CONTEXT_TYPE_USER) && !contextType.equals(CONTEXT_TYPE_DEVICE)
                && !contextType.equals(CONTEXT_TYPE_AMBIENT) && !contextType.equals(CONTEXT_TYPE_VEHICLE)) {
            throw new IllegalArgumentException();
        }
        // (phones disagreed on whether it's the user's or the device's)
        boolean fits = (quantity == null || quantity.equals("acceleration"))
            && (contextType == null || contextType.equals(CONTEXT_TYPE_USER) || contextType.equals(CONTEXT_TYPE_DEVICE));
        return fits && Phone.tilt(null) ? contextType == null ? get() : new SensorInfo[] { get()[0] } : new SensorInfo[0];
    }

    public static SensorInfo[] find(String url) {
        if (!url.startsWith("sensor:")) {
            throw new IllegalArgumentException();
        }
        int end = url.indexOf(';');
        String quantity = url.substring(7, end < 0 ? url.length() : end);
        String context = null, model = null;
        while (end >= 0) {
            int from = end + 1;
            end = url.indexOf(';', from);
            String part = url.substring(from, end < 0 ? url.length() : end);
            if (part.startsWith("contextType=")) {
                context = part.substring(12);
            } else if (part.startsWith("model=")) {
                model = part.substring(6);
            } else if (part.startsWith("location=")) {
                return new SensorInfo[0];
            } else if (part.indexOf('=') < 0) {
                throw new IllegalArgumentException();
            }
        }
        SensorInfo[] all = find(quantity, context);
        if (model == null || all.length == 0) {
            return all;
        }
        all = get();
        for (int i = 0; i < all.length; i++) {
            if (all[i].getModel().equals(model)) {
                return new SensorInfo[] { all[i] };
            }
        }
        return new SensorInfo[0];
    }

    public ChannelInfo[] getChannelInfos() {
        return new ChannelInfo[] { channels[0], channels[1], channels[2] };
    }

    public int getConnectionType() {
        return CONN_EMBEDDED;
    }

    public String getContextType() {
        return CONTEXT_TYPE_USER;
    }

    public String getDescription() {
        return "Accelerometer: how the phone is tilted and moved, along its axes x, y and z";
    }

    public int getMaxBufferSize() {
        return LARGEST_BUFFER;
    }

    public String getModel() {
        return model;
    }

    public Object getProperty(String name) {
        if (name.equals(PROP_MAX_RATE)) {
            return new Float(1000f / EVERY);
        }
        throw new IllegalArgumentException();
    }

    public String[] getPropertyNames() {
        return new String[] { NAMES[0] };
    }

    public String getQuantity() {
        return "acceleration";
    }

    public String getUrl() {
        return URL + model;
    }

    public boolean isAvailabilityPushSupported() {
        return false;
    }

    public boolean isAvailable() {
        return true;
    }

    public boolean isConditionPushSupported() {
        return false;
    }
}
