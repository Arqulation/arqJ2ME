/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

// The phone has one sensor (arq/Tilt, listed twice), always there or never, so nobody has to be told that it comes or goes
public final class SensorManager {
    private SensorManager() {
    }

    public static void addSensorListener(SensorListener listener, SensorInfo info) {
    }

    public static void addSensorListener(SensorListener listener, String quantity) {
    }

    public static SensorInfo[] findSensors(String url) {
        return arq.Tilt.find(url);
    }

    public static SensorInfo[] findSensors(String quantity, String contextType) {
        return arq.Tilt.find(quantity, contextType);
    }

    public static void removeSensorListener(SensorListener listener) {
    }
}
