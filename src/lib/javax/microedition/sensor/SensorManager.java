/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

// The phone has no sensors
public final class SensorManager {
    private SensorManager() {
    }

    public static void addSensorListener(SensorListener listener, SensorInfo info) {
    }

    public static void addSensorListener(SensorListener listener, String quantity) {
    }

    public static SensorInfo[] findSensors(String url) {
        return new SensorInfo[0];
    }

    public static SensorInfo[] findSensors(String quantity, String contextType) {
        return new SensorInfo[0];
    }

    public static void removeSensorListener(SensorListener listener) {
    }
}
