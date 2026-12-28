/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.pim;

import java.io.InputStream;
import java.io.OutputStream;
import java.io.UnsupportedEncodingException;

// The phone's contacts and calendar: this one keeps none, as phones could, and says so in the way games look out for
public class PIM {
    public static final int CONTACT_LIST = 1, READ_ONLY = 1, EVENT_LIST = 2, WRITE_ONLY = 2, READ_WRITE = 3, TODO_LIST = 3;

    private static final PIM only = new PIM();

    PIM() {
    }

    public static PIM getInstance() {
        return only;
    }

    private static void check(int type) {
        if (type < CONTACT_LIST || type > TODO_LIST) {
            throw new IllegalArgumentException();
        }
    }

    public PIMList openPIMList(int type, int mode) throws PIMException {
        check(type);
        if (mode < READ_ONLY || mode > READ_WRITE) {
            throw new IllegalArgumentException();
        }
        throw new PIMException("no lists", PIMException.FEATURE_NOT_SUPPORTED);
    }

    public PIMList openPIMList(int type, int mode, String name) throws PIMException {
        if (name == null) {
            throw new NullPointerException();
        }
        return openPIMList(type, mode);
    }

    public String[] listPIMLists(int type) {
        check(type);
        return new String[0];
    }

    public PIMItem[] fromSerialFormat(InputStream in, String encoding) throws PIMException, UnsupportedEncodingException {
        throw new PIMException("no lists", PIMException.FEATURE_NOT_SUPPORTED);
    }

    public void toSerialFormat(PIMItem item, OutputStream out, String encoding, String format) throws PIMException, UnsupportedEncodingException {
        throw new PIMException("no lists", PIMException.FEATURE_NOT_SUPPORTED);
    }

    public String[] supportedSerialFormats(int type) {
        check(type);
        return new String[0];
    }
}
