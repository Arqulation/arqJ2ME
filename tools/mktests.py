#!/usr/bin/env python3
# Copyright (c) 2026 Magnominus
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compiles the test programs (tests/java, against the class library, and tests/java/*.asm with tools/jasm.py)
into tests/tests.jar, and with --expect writes what a desktop's Java prints for them to tests/expected.

usage: mktests.py [--expect]"""
import os
import subprocess
import sys
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TESTS = os.path.join(ROOT, "tests")
JAVA = os.path.join(TESTS, "java")
sys.path.insert(0, os.path.join(ROOT, "tools"))


def main():
    with tempfile.TemporaryDirectory() as folder:
        library, classes = os.path.join(folder, "library"), os.path.join(folder, "classes")
        os.makedirs(classes)
        subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mklib.py"), "--classes", library], check=True)
        sources = sorted(os.path.join(at, f) for at, _, files in os.walk(JAVA) for f in files if f.endswith(".java"))
        subprocess.run(["javac", "-J-Xmx512m", "-source", "8", "-target", "8", "-bootclasspath", library, "-Xlint:-options", "-nowarn",
                        "-encoding", "UTF-8", "-g:lines", "-d", classes] + sources, check=True)
        import jasm
        for name in sorted(f for f in os.listdir(JAVA) if f.endswith(".asm")):
            with open(os.path.join(JAVA, name)) as f:
                made, data = jasm.assemble(f.read())
            with open(os.path.join(classes, made + ".class"), "wb") as f:
                f.write(data)
        with zipfile.ZipFile(os.path.join(TESTS, "tests.jar"), "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr(zipfile.ZipInfo("META-INF/MANIFEST.MF", (1980, 1, 1, 0, 0, 0)), "Manifest-Version: 1.0\r\nMain-Class: Speed\r\n",
                       zipfile.ZIP_DEFLATED)
            for name in sorted(os.path.relpath(os.path.join(at, f), classes) for at, _, files in os.walk(classes) for f in files):
                with open(os.path.join(classes, name), "rb") as f:
                    z.writestr(zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0)), f.read(), zipfile.ZIP_DEFLATED)
        if sys.argv[1:] == ["--expect"]:
            os.makedirs(os.path.join(TESTS, "expected"), exist_ok=True)
            for name in ["Numbers", "Objects", "Texts", "Threads", "Garbage", "Speed", "Odd", "Markup"]:
                # (-Xverify:none: the assembled ones have no stack maps; the heap is as the test's)
                run = subprocess.run(["java", "-Xmx64m", "-XX:+UseSerialGC", "-Xss512k", "-XX:+UnlockDiagnosticVMOptions", "-XX:-BytecodeVerificationRemote",
                                      "-Duser.timezone=GMT", "-cp",
                                      classes, name], capture_output=True, text=True)
                if run.returncode:
                    sys.exit(f"{name}: {run.stderr}")
                with open(os.path.join(TESTS, "expected", name + ".txt"), "w") as f:
                    f.write(run.stdout)


main()
