/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

import javax.microedition.io.Connection;

// The phone's Bluetooth is off
public class LocalDevice {
    private LocalDevice() {
    }

    public static LocalDevice getLocalDevice() throws BluetoothStateException {
        throw new BluetoothStateException();
    }

    public static String getProperty(String property) {
        return null;
    }

    public DiscoveryAgent getDiscoveryAgent() {
        return new DiscoveryAgent();
    }

    public String getFriendlyName() {
        return null;
    }

    public DeviceClass getDeviceClass() {
        return null;
    }

    public boolean setDiscoverable(int mode) throws BluetoothStateException {
        throw new BluetoothStateException();
    }

    public String getBluetoothAddress() {
        return "000000000000";
    }

    public int getDiscoverable() {
        return DiscoveryAgent.NOT_DISCOVERABLE;
    }

    public ServiceRecord getRecord(Connection notifier) {
        throw new IllegalArgumentException();
    }

    public void updateRecord(ServiceRecord srvRecord) throws ServiceRegistrationException {
        throw new ServiceRegistrationException();
    }
}
