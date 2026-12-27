/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.xml.rpc;

import javax.xml.namespace.QName;

public interface FaultDetailHandler {
    Element handleFault(QName name);
}
