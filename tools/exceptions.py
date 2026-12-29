#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes the class library's exceptions, which differ only in their names: src/lib/<package>/<name>.java.

usage: exceptions.py src/lib"""
import os
import sys

# Name, superclass, and the constructors: 0 for none but the plain one, 1 for a message too
CLASSES = """
java.lang Exception Throwable 1
java.lang Error Throwable 1
java.lang RuntimeException Exception 1
java.lang ArithmeticException RuntimeException 1
java.lang ArrayStoreException RuntimeException 1
java.lang ClassCastException RuntimeException 1
java.lang ClassNotFoundException Exception 1
java.lang IllegalAccessException Exception 1
java.lang IllegalArgumentException RuntimeException 1
java.lang IllegalMonitorStateException RuntimeException 1
java.lang IllegalStateException RuntimeException 1
java.lang IllegalThreadStateException IllegalArgumentException 1
java.lang IndexOutOfBoundsException RuntimeException 1
java.lang InstantiationException Exception 1
java.lang InterruptedException Exception 1
java.lang NegativeArraySizeException RuntimeException 1
java.lang NullPointerException RuntimeException 1
java.lang NumberFormatException IllegalArgumentException 1
java.lang SecurityException RuntimeException 1
java.lang UnsupportedOperationException RuntimeException 1
java.lang LinkageError Error 1
java.lang NoClassDefFoundError LinkageError 1
java.lang VerifyError LinkageError 1
java.lang UnsatisfiedLinkError LinkageError 1
java.lang IncompatibleClassChangeError LinkageError 1
java.lang AbstractMethodError IncompatibleClassChangeError 1
java.lang InstantiationError IncompatibleClassChangeError 1
java.lang NoSuchFieldError IncompatibleClassChangeError 1
java.lang NoSuchMethodError IncompatibleClassChangeError 1
java.lang VirtualMachineError Error 1
java.lang OutOfMemoryError VirtualMachineError 1
java.lang StackOverflowError VirtualMachineError 1
java.io IOException Exception 1
java.io EOFException IOException 1
java.io InterruptedIOException IOException 1
java.io UnsupportedEncodingException IOException 1
java.io UTFDataFormatException IOException 1
java.util EmptyStackException RuntimeException 0
java.util NoSuchElementException RuntimeException 1
javax.microedition.io.file ConnectionClosedException RuntimeException 1
javax.microedition.io.file IllegalModeException RuntimeException 1
javax.xml.parsers ParserConfigurationException Exception 1
javax.xml.parsers FactoryConfigurationError Error 1
org.xml.sax SAXException Exception 1
org.xml.sax SAXNotRecognizedException SAXException 1
org.xml.sax SAXNotSupportedException SAXException 1
"""

for line in CLASSES.split("\n"):
    if not line:
        continue
    package, name, base, message = line.split()
    more = "    public int bytesTransferred;\n\n" if name == "InterruptedIOException" else ""
    text = f"""/* Copyright (c) 2026 Magnominus
 * SPDX-License-Identifier: GPL-2.0-or-later */

// Made by tools/exceptions.py

package {package};

public class {name} extends {base} {{
{more}    public {name}() {{
    }}
"""
    if message == "1":
        text += f"""
    public {name}(String message) {{
        super(message);
    }}
"""
    path = os.path.join(sys.argv[1], *package.split("."), name + ".java")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text + "}\n")
