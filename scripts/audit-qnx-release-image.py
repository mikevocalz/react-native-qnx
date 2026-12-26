#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Record hardening evidence for all native executables and DSOs in an unpacked image."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess
import sys

MACHINES = {"aarch64": 183, "x86_64": 62}
CHECKER = Path(__file__).resolve().with_name("check-qnx-binary-hardening.sh")


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def elf_inventory(root, architecture):
    def fail(error):
        raise error

    files = {}
    for directory, dirs, names in os.walk(root, onerror=fail, followlinks=False):
        dirs.sort()
        for name in sorted(names):
            path = Path(directory) / name
            if not stat.S_ISREG(path.lstat().st_mode):
                continue
            with path.open("rb") as source:
                header = source.read(64)
            if not header.startswith(b"\x7fELF"):
                continue
            if len(header) < 64 or header[4:7] != bytes((2, 1, 1)):
                raise ValueError(f"invalid or unsupported QNX ELF header: {path}")
            if int.from_bytes(header[16:18], "little") not in (2, 3):
                continue
            if int.from_bytes(header[18:20], "little") != MACHINES[architecture]:
                raise ValueError(f"ELF architecture does not match {architecture}: {path}")
            files[path.relative_to(root).as_posix()] = digest(path)
    if not files:
        raise ValueError("unpacked root contains no ELF executables or shared libraries")
    return files


def audit(args):
    root = args.root.resolve(strict=True)
    image = args.image.resolve(strict=True)
    evidence = args.evidence.resolve()
    if not root.is_dir() or root == Path("/") or not image.is_file():
        raise ValueError("use a regular image file and its offline unpacked root, not /")
    if evidence.is_relative_to(root):
        raise ValueError("evidence must be outside the audited root")
    if image.is_relative_to(root):
        raise ValueError("source image must be outside the audited root")
    for runpath in args.allow_runpath:
        if not runpath.startswith("/") or ":" in runpath:
            raise ValueError("allow-runpath requires one absolute directory per option")

    files = elf_inventory(root, args.arch)
    image_hash = digest(image)
    evidence.mkdir(exist_ok=False)
    checker = ["bash", str(CHECKER), "--require-fortify"]
    for path in args.allow_runpath:
        checker.extend(("--allow-runpath", path))

    failed = False
    paths = [str(root / path) for path in files]
    with (evidence / "binary-hardening.log").open("w") as log:
        for start in range(0, len(paths), 64):
            result = subprocess.run(checker + paths[start:start + 64], stdout=log,
                                    stderr=subprocess.STDOUT, check=False)
            failed |= result.returncode != 0
    if files != elf_inventory(root, args.arch) or image_hash != digest(image):
        raise ValueError("image or unpacked ELF inventory changed during audit; evidence is incomplete")

    report = {
        "schema": 1, "architecture": args.arch, "image_sha256": image_hash,
        "allowed_runpaths": args.allow_runpath, "elf_sha256": files,
        "binary_hardening_passed": not failed,
    }
    (evidence / "binary-hardening.json").write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    print(f"{'FAIL' if failed else 'PASS'}: binary hardening for {len(files)} ELFs; evidence: {evidence}")
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--arch", choices=MACHINES, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--allow-runpath", action="append", default=[])
    try:
        return audit(parser.parse_args())
    except (OSError, ValueError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
