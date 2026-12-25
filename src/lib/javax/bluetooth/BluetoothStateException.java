/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

import java.io.IOException;

public class BluetoothStateException extends IOException {
    public BluetoothStateException() {
    }

    public BluetoothStateException(String message) {
        super(message);
    }
}
