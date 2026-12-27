/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

package javax.microedition.xml.rpc;

import javax.microedition.io.ConnectionNotFoundException;
import javax.xml.namespace.QName;
import javax.xml.rpc.JAXRPCException;

// A call to a service on the net. The phone isn't on it, so every one fails as one out of reach does
public class Operation {
    public static final String SOAPACTION_URI_PROPERTY = "javax.xml.rpc.soap.http.soapaction.uri";

    protected Operation() {
    }

    public static Operation newInstance(QName name, Element input, Element output) {
        return new Operation();
    }

    public static Operation newInstance(QName name, Element input, Element output, FaultDetailHandler handler) {
        return new Operation();
    }

    public void setProperty(String name, String value) {
        if (name == null || value == null) {
            throw new IllegalArgumentException();
        }
    }

    public Object invoke(Object parameters) throws JAXRPCException {
        throw new JAXRPCException(new ConnectionNotFoundException());
    }
}
