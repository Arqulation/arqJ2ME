/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.wireless.messaging;

import java.util.Date;

public interface Message {
    String getAddress();

    void setAddress(String addr);

    Date getTimestamp();
}
