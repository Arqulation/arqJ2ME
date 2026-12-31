/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package arq;

import javax.microedition.sensor.ChannelInfo;
import javax.microedition.sensor.MeasurementRange;
import javax.microedition.sensor.Unit;

final class TiltChannel implements ChannelInfo {
    private static final int LARGEST = 1962;   // twice the earth's pull

    private final String name;
    private final boolean fractions;

    TiltChannel(String name, boolean fractions) {
        this.name = name;
        this.fractions = fractions;
    }

    public float getAccuracy() {
        return 0.01f;
    }

    public int getDataType() {
        return fractions ? TYPE_DOUBLE : TYPE_INT;
    }

    public MeasurementRange[] getMeasurementRanges() {
        double unit = fractions ? 0.01 : 1;
        return new MeasurementRange[] { new MeasurementRange(-LARGEST * unit, LARGEST * unit, unit) };
    }

    public String getName() {
        return name;
    }

    public int getScale() {
        return fractions ? 0 : -2;
    }

    public Unit getUnit() {
        return Unit.getUnit("m/s^2");
    }
}
