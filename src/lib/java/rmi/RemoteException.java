/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package java.rmi;

import java.io.IOException;

public class RemoteException extends IOException {
    public Throwable detail;

    public RemoteException() {
    }

    public RemoteException(String message) {
        super(message);
    }

    public RemoteException(String message, Throwable detail) {
        super(message);
        this.detail = detail;
    }

    public String getMessage() {
        return detail == null ? super.getMessage() : super.getMessage() + "; nested exception is: \n\t" + detail.toString();
    }
}
