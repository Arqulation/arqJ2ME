/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package com.siemens.mp.io;

public interface ConnectionListener {
    void receiveData(byte[] data);
}
