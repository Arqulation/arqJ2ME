/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.content;

public interface ContentHandlerServer extends ContentHandler {
    Invocation getRequest(boolean wait);

    void cancelGetRequest();

    boolean finish(Invocation invocation, int status);

    void setListener(RequestListener listener);

    String getAccessAllowed(int index);

    int accessAllowedCount();

    boolean isAccessAllowed(String id);
}
