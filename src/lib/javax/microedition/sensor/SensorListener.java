/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

public interface SensorListener {
    void sensorAvailable(SensorInfo info);

    void sensorUnavailable(SensorInfo info);
}
