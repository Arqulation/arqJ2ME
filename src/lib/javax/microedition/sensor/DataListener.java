/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

public interface DataListener {
    void dataReceived(SensorConnection sensor, Data[] data, boolean isDataLost);
}
