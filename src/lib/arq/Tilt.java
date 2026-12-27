/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import javax.microedition.sensor.ChannelInfo;
import javax.microedition.sensor.SensorInfo;

// The phone's one sensor, for how it's tilted: along the screen to the right, up it, and out of it, in hundredths of a
// metre per second squared (whole numbers, which some games take without asking)
public final class Tilt implements SensorInfo {
    static final int LARGEST_BUFFER = 256;
    static final int EVERY = 25;   // ms between two samples

    private static final String URL = "sensor:acceleration;contextType=user;model=arqJ2ME";
    private static final String[] NAMES = { PROP_MAX_RATE };
    private static Tilt only;

    final TiltChannel[] channels = { new TiltChannel("axis_x"), new TiltChannel("axis_y"), new TiltChannel("axis_z") };

    private Tilt() {
    }

    private static synchronized Tilt get() {
        if (only == null) {
            only = new Tilt();
        }
        return only;
    }

    // It alone when it fits what's asked for (null for anything), or none
    public static SensorInfo[] find(String quantity, String contextType) {
        if (contextType != null && !contextType.equals(CONTEXT_TYPE_USER) && !contextType.equals(CONTEXT_TYPE_DEVICE)
                && !contextType.equals(CONTEXT_TYPE_AMBIENT) && !contextType.equals(CONTEXT_TYPE_VEHICLE)) {
            throw new IllegalArgumentException();
        }
        // (phones disagreed on whether it's the user's or the device's)
        boolean fits = (quantity == null || quantity.equals("acceleration"))
            && (contextType == null || contextType.equals(CONTEXT_TYPE_USER) || contextType.equals(CONTEXT_TYPE_DEVICE));
        return fits && Phone.tilt(null) ? new SensorInfo[] { get() } : new SensorInfo[0];
    }

    public static SensorInfo[] find(String url) {
        if (!url.startsWith("sensor:")) {
            throw new IllegalArgumentException();
        }
        int end = url.indexOf(';');
        String quantity = url.substring(7, end < 0 ? url.length() : end);
        String context = null;
        while (end >= 0) {
            int from = end + 1;
            end = url.indexOf(';', from);
            String part = url.substring(from, end < 0 ? url.length() : end);
            if (part.startsWith("contextType=")) {
                context = part.substring(12);
            } else if (part.startsWith("model=") && !part.equals("model=arqJ2ME") || part.startsWith("location=")) {
                return new SensorInfo[0];
            } else if (part.indexOf('=') < 0) {
                throw new IllegalArgumentException();
            }
        }
        return find(quantity, context);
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
        return "arqJ2ME";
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
        return URL;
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
