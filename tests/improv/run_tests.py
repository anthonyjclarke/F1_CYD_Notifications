#!/usr/bin/env python3
"""Exercise the unchanged vendored Improv source against serial/Wi-Fi stubs."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="f1-improv-tests-") as temp:
    executable = Path(temp) / "test_improv"
    subprocess.run([
        "c++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-g",
        "-DARDUINO=10819", "-DARDUINO_ARCH_ESP32=1",
        "-I", str(HERE / "stubs"), "-I", str(ROOT / "lib/ImprovWiFi/src"),
        str(HERE / "test_improv.cpp"),
        str(ROOT / "lib/ImprovWiFi/src/ImprovWiFiLibrary.cpp"),
        "-o", str(executable),
    ], check=True)
    subprocess.run([str(executable)], check=True)
