#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compiles the class library (src/lib) and writes it into src/vm/library.inc, the C array the machine reads
it from, so building the emulator needs no Java. Run it after changing src/lib and commit both.

usage: mklib.py            write src/vm/library.inc
       mklib.py --check    fail when it isn't what src/lib gives (in CI)
       mklib.py --classes DIR   leave the class files in DIR too, for compiling programs against

The bytes depend on the compiler's version, so it has to be the one named here."""
import io
import os
import re
import subprocess
import sys
import tempfile
import zipfile

JAVAC = "21"    # Ubuntu 24.04's openjdk-21-jdk-headless
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(ROOT, "src", "lib")
OUTPUT = os.path.join(ROOT, "src", "vm", "library.inc")


def files(folder, end):
    found = []
    for path, _, names in os.walk(folder):
        found += [os.path.relpath(os.path.join(path, n), folder) for n in names if n.endswith(end)]
    return sorted(found)


def compile_to(folder):
    version = subprocess.run(["javac", "-version"], capture_output=True, text=True, check=True)
    text = version.stdout + version.stderr
    if not re.match(r"javac %s\b" % JAVAC, text):
        sys.exit(f"mklib.py needs javac {JAVAC}, and this is {text.strip()}")
    sources = [os.path.join(SOURCE, f) for f in files(SOURCE, ".java")]
    # (Its own java.lang, with nothing of the desktop's to see)
    done = subprocess.run(["javac", "-J-Xmx256m", "-J-XX:+UseSerialGC", "-source", "8", "-target", "8", "-bootclasspath", folder, "-Xlint:-options", "-g:none",
                    "-encoding", "UTF-8", "-d", folder] + sources)
    if done.returncode:
        sys.exit(f"javac failed ({done.returncode})")


def library(folder):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
        for name in files(folder, ".class"):
            with open(os.path.join(folder, name), "rb") as f:
                z.writestr(zipfile.ZipInfo(name.replace(os.sep, "/"), (1980, 1, 1, 0, 0, 0)), f.read())
    data = out.getvalue()
    lines = ["// Made by tools/mklib.py from src/lib: the class library, a .jar of its class files", ""]
    lines.append("const uint8_t libraryJar[] = {")
    for i in range(0, len(data), 40):
        lines.append("".join("%d," % b for b in data[i:i + 40]))
    lines += ["};", "const size_t librarySize = sizeof(libraryJar);", ""]
    return "\n".join(lines)


def main():
    with tempfile.TemporaryDirectory() as temporary:
        folder = sys.argv[2] if sys.argv[1:2] == ["--classes"] else temporary
        os.makedirs(folder, exist_ok=True)
        compile_to(folder)
        text = library(folder)
    if sys.argv[1:] == ["--check"]:
        with open(OUTPUT) as f:
            if f.read() != text:
                sys.exit("src/vm/library.inc isn't what src/lib gives: run tools/mklib.py")
        return
    with open(OUTPUT, "w") as f:
        f.write(text)


main()
