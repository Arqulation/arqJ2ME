/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.wireless.messaging;

public interface TextMessage extends Message {
    String getPayloadText();

    void setPayloadText(String data);
}
