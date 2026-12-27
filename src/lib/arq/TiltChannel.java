/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import javax.microedition.sensor.ChannelInfo;
import javax.microedition.sensor.MeasurementRange;
import javax.microedition.sensor.Unit;

final class TiltChannel implements ChannelInfo {
    private static final int LARGEST = 1962;   // twice the earth's pull

    private final String name;

    TiltChannel(String name) {
        this.name = name;
    }

    public float getAccuracy() {
        return 0.01f;
    }

    public int getDataType() {
        return TYPE_INT;
    }

    public MeasurementRange[] getMeasurementRanges() {
        return new MeasurementRange[] { new MeasurementRange(-LARGEST, LARGEST, 1) };
    }

    public String getName() {
        return name;
    }

    public int getScale() {
        return -2;
    }

    public Unit getUnit() {
        return Unit.getUnit("m/s^2");
    }
}
