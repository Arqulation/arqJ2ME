/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.sensor;

import java.io.IOException;
import javax.microedition.io.Connection;

public interface SensorConnection extends Connection {
    int STATE_OPENED = 1;
    int STATE_LISTENING = 2;
    int STATE_CLOSED = 4;

    Data[] getData(int bufferSize) throws IOException;

    Data[] getData(int bufferSize, long bufferingPeriod, boolean timestamps, boolean uncertainty, boolean validity) throws IOException;

    int[] getErrorCodes();

    String getErrorText(int errorCode);

    SensorInfo getSensorInfo();

    int getState();

    void removeDataListener();

    void setDataListener(DataListener listener, int bufferSize);

    void setDataListener(DataListener listener, int bufferSize, long bufferingPeriod, boolean timestamps, boolean uncertainty, boolean validity);
}
