/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

import java.io.IOException;

public class ServiceRegistrationException extends IOException {
    public ServiceRegistrationException() {
    }

    public ServiceRegistrationException(String message) {
        super(message);
    }
}
