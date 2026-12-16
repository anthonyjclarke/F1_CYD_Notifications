#!/usr/bin/env python3
"""Test production administrator credentials, recovery button and early request guard."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="f1-admin-tests-") as temp:
    executable = Path(temp) / "test_admin"
    subprocess.run([
        "c++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
        "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-g",
        "-I", str(HERE / "stubs"), "-I", str(ROOT / "include"),
        str(HERE / "test_admin.cpp"), "-o", str(executable),
    ], check=True)
    subprocess.run([str(executable)], check=True)
