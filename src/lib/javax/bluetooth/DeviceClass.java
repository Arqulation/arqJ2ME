/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

public class DeviceClass {
    private final int record;

    public DeviceClass(int record) {
        this.record = record;
    }

    public int getServiceClasses() {
        return record & 0xffe000;
    }

    public int getMajorDeviceClass() {
        return record & 0x1f00;
    }

    public int getMinorDeviceClass() {
        return record & 0xfc;
    }
}
