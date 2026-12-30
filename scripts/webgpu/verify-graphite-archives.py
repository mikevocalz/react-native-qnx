# SPDX-License-Identifier: MIT
"""Reject incompatible static archives before linking the QNX Graphite probe."""

import argparse
import os
import re
import struct
import subprocess
import sys
from pathlib import Path


ELF64_LE = b"\x7fELF\x02\x01\x01"
AR_MAGIC = b"!<arch>\n"
AARCH64 = 183
RELOCATABLE = 1
DAWN_C_EXPORT = re.compile(r"^(?:wgpu[A-Z]\w*|dawnProcSetProcs)\s+[A-Za-z]\s")


def verify_members(path):
    """Check ELF class, byte order, type and machine; this is not OS ABI proof."""
    count = 0
    with path.open("rb") as stream:
        size = os.fstat(stream.fileno()).st_size
        if stream.read(8) != AR_MAGIC:
            raise ValueError(f"{path}: expected a regular static archive (not thin)")
        while stream.tell() < size:
            header = stream.read(60)
            if len(header) != 60 or header[58:] != b"`\n":
                raise ValueError(f"{path}: malformed archive member header")
            field = header[48:58].strip()
            if not field.isdigit():
                raise ValueError(f"{path}: invalid archive member size")
            length = int(field)
            start = stream.tell()
            end = start + length + (length & 1)
            if end > size:
                raise ValueError(f"{path}: truncated archive member")
            name = header[:16].strip()
            if name.startswith(b"#1/"):
                width = name[3:]
                if not width.isdigit() or int(width) > length:
                    raise ValueError(f"{path}: invalid archive member name")
                width = int(width)
                # Only a short prefix is needed to identify BSD symbol tables.
                name = stream.read(min(width, 32)).rstrip(b"\x00")
                stream.seek(start + width)
                length -= width
            if name not in (b"/", b"//", b"/SYM64/") and not name.startswith(b"__.SYMDEF"):
                obj = stream.read(min(length, 64))
                if (
                    len(obj) != 64
                    or not obj.startswith(ELF64_LE)
                    or struct.unpack_from("<HH", obj, 16) != (RELOCATABLE, AARCH64)
                ):
                    label = name.decode("ascii", errors="replace")
                    raise ValueError(f"{path}({label}): expected a little-endian AArch64 ELF object")
                count += 1
            stream.seek(end)
    if not count:
        raise ValueError(f"{path}: no AArch64 object members")


def verify(*, nm, dawn, skia):
    files = [dawn.resolve(strict=True), *(path.resolve(strict=True) for path in skia)]
    if len(set(files)) != len(files):
        raise ValueError("Dawn and Skia archive paths must be distinct")
    for path in files:
        if not path.is_file():
            raise ValueError(f"{path}: expected an archive file")
        verify_members(path)
    for path in files[1:]:
        result = subprocess.run(
            [nm, "-g", "--defined-only", "-P", str(path)],
            check=True,
            capture_output=True,
            text=True,
            env={**os.environ, "LC_ALL": "C"},
        )
        for line in result.stdout.splitlines():
            if DAWN_C_EXPORT.match(line):
                raise ValueError(f"{path}: duplicate Dawn implementation ({line.split()[0]})")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nm", required=True)
    parser.add_argument("--dawn", required=True, type=Path)
    parser.add_argument("--skia", required=True, type=Path, nargs="+")
    args = parser.parse_args()
    try:
        verify(nm=args.nm, dawn=args.dawn, skia=args.skia)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        print(f"Graphite archive check failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
