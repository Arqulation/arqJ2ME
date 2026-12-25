/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.bluetooth;

import java.io.IOException;

public interface ServiceRecord {
    int NOAUTHENTICATE_NOENCRYPT = 0;
    int AUTHENTICATE_NOENCRYPT = 1;
    int AUTHENTICATE_ENCRYPT = 2;

    DataElement getAttributeValue(int attrID);

    RemoteDevice getHostDevice();

    int[] getAttributeIDs();

    boolean populateRecord(int[] attrIDs) throws IOException;

    String getConnectionURL(int requiredSecurity, boolean mustBeMaster);

    void setDeviceServiceClasses(int classes);

    boolean setAttributeValue(int attrID, DataElement attrValue);
}
