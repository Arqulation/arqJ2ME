/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.io;

import java.io.IOException;

public interface DatagramConnection extends Connection {
    int getMaximumLength() throws IOException;

    int getNominalLength() throws IOException;

    void send(Datagram d) throws IOException;

    void receive(Datagram d) throws IOException;

    Datagram newDatagram(int size) throws IOException;

    Datagram newDatagram(int size, String address) throws IOException;

    Datagram newDatagram(byte[] data, int size) throws IOException;

    Datagram newDatagram(byte[] data, int size, String address) throws IOException;
}
