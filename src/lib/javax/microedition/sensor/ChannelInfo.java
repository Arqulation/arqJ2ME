/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

public interface ChannelInfo {
    int TYPE_DOUBLE = 1;
    int TYPE_INT = 2;
    int TYPE_OBJECT = 4;

    float getAccuracy();

    int getDataType();

    MeasurementRange[] getMeasurementRanges();

    String getName();

    int getScale();

    Unit getUnit();
}
