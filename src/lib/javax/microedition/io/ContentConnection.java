/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.io;

public interface ContentConnection extends StreamConnection {
    String getType();

    String getEncoding();

    long getLength();
}
