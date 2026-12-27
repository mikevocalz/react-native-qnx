# SPDX-License-Identifier: MIT
"""Archive preflight regression tests, without a QNX SDK or GPU."""

import runpy
import shutil
import struct
import tempfile
import unittest
from pathlib import Path


verify = runpy.run_path(str(Path(__file__).with_name("verify-graphite-archives.py")))["verify"]
verify_members = verify.__globals__["verify_members"]


def elf(machine=183):
    """Minimal synthetic ELF64 object header for classifier unit tests."""
    return b"\x7fELF\x02\x01\x01" + bytes(9) + struct.pack("<HH", 1, machine) + bytes(44)


def archive(path, *members):
    with path.open("wb") as stream:
        stream.write(b"!<arch>\n")
        for name, body in members:
            header = f"{name:<16}{0:<12}{0:<6}{0:<6}{644:<8}{len(body):<10}`\n"
            stream.write(header.encode("ascii"))
            stream.write(body)
            if len(body) & 1:
                stream.write(b"\n")
    return path


class ArchiveTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def test_plain_and_extended_member_names(self):
        lib = archive(
            self.root / "lib.a",
            ("/", b"index"),
            ("//", b"long-name.o/\n"),
            ("/0", elf()),
            ("#1/20", b"darwin-name.o\0\0\0\0\0\0\0" + elf()),
        )
        verify_members(lib)

    def test_wrong_machine_or_empty(self):
        for contents in ((("host.o/", elf(62)),), ()):
            with self.subTest(contents=contents):
                lib = archive(self.root / "lib.a", *contents)
                with self.assertRaises(ValueError):
                    verify_members(lib)

    def test_truncated_and_thin(self):
        lib = archive(self.root / "lib.a", ("skia.o/", elf()))
        lib.write_bytes(lib.read_bytes()[:-1])
        with self.assertRaisesRegex(ValueError, "truncated"):
            verify_members(lib)
        lib.write_bytes(b"!<thin>\n")
        with self.assertRaisesRegex(ValueError, "not thin"):
            verify_members(lib)

    def test_aliases_rejected(self):
        lib = archive(self.root / "dawn.a", ("dawn.o/", elf()))
        alias = self.root / "skia.a"
        alias.symlink_to(lib)
        with self.assertRaisesRegex(ValueError, "paths must be distinct"):
            verify(nm=shutil.which("nm") or "nm", dawn=lib, skia=[alias])


if __name__ == "__main__":
    unittest.main()
