"""Compile the production plugin transaction with native test IO/FSA shims.

The transaction, journal parser, ZIP validation, recovery and staging code are
read directly from platform.cpp so these tests cannot drift to a second model.
"""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "source/platform.cpp").read_text(encoding="utf-8")
a = source.index("std::string pluginReceiptPath(")
b = source.index("\n}\n\nbool runInheritedRepairTask", a)
c = source.index("static bool inspectPluginInstallImpl(")
d = source.index("\nbool inspectPluginInstall(", c)
with tempfile.TemporaryDirectory(prefix="hq-plugin-test-") as directory:
    temporary = Path(directory)
    (temporary / "plugin_transaction_impl.inc").write_text(source[a:b] + "\n" + source[c:d], encoding="utf-8")
    binary = temporary / "plugin-transaction-tests"
    command = ["c++", "-std=c++20", "-O2", "-Wall", "-Wextra", "-Werror", "-pthread",
        "-I" + str(root / "tests/fake_sdl"), "-I" + str(root / "include"), "-I" + str(root / "source"),
        "-I" + str(temporary), str(root / "tests/plugin_transaction_tests.cpp"),
        str(root / "source/model.cpp"), str(root / "source/sha256.cpp"), "-lzip", "-o", str(binary)]
    if os.environ.get("PLUGIN_TEST_SANITIZE"):
        command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
    subprocess.run(command, check=True)
    subprocess.run([str(binary)], cwd=root, check=True, timeout=90)
    archive = os.environ.get("STARPAD_TEST_ARCHIVE")
    if archive:
        subprocess.run([str(binary), str(Path(archive).resolve())], cwd=root, check=True, timeout=180)
