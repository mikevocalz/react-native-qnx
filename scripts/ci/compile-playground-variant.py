#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile vnext/probes/playground/main.cpp once more with window chrome off.

    python3 -I scripts/ci/compile-playground-variant.py <build dir> [target]

<build dir> is a host build configured with RNQNX_ENABLE_DEV_SUPPORT=ON,
RNQNX_ENABLE_WINDOW_CHROME=ON and CMAKE_EXPORT_COMPILE_COMMANDS=ON; target
defaults to rnqnx_playground_host. The script takes that target's own compile
command for main.cpp from compile_commands.json, sets
RNQNX_ENABLE_WINDOW_CHROME and RNQNX_ENABLE_WINDOW_API (which needs chrome) to
0, and runs it with -fsyntax-only. That is the main.cpp a build with
development support and no window chrome compiles: PR 323 fixed a break that
only showed in that combination. The include paths are those of the chrome
build, a superset, which cannot hide an undeclared name.
"""
import json
import shlex
import subprocess
import sys
from pathlib import Path

FLIPS = {
    "-DRNQNX_ENABLE_WINDOW_CHROME=1": "-DRNQNX_ENABLE_WINDOW_CHROME=0",
    "-DRNQNX_ENABLE_WINDOW_API=1": "-DRNQNX_ENABLE_WINDOW_API=0",
}
# Flags that write files; a syntax-only run must not touch the build tree.
DROP_WITH_VALUE = {"-o", "-MF", "-MT", "-MQ"}
DROP = {"-c", "-MD", "-MMD"}


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print(__doc__.strip().splitlines()[2].strip(), file=sys.stderr)
        return 2
    build = Path(sys.argv[1]).resolve()
    target = sys.argv[2] if len(sys.argv) == 3 else "rnqnx_playground_host"
    entries = json.loads((build / "compile_commands.json").read_text())
    marker = f"CMakeFiles/{target}.dir/"
    matches = [
        e for e in entries
        if e["file"].endswith("vnext/probes/playground/main.cpp")
        and marker in (e.get("output", "") + e.get("command", ""))
    ]
    if len(matches) != 1:
        print(f"expected one main.cpp entry for {target}, found {len(matches)}", file=sys.stderr)
        return 1
    entry = matches[0]
    args = entry["arguments"] if "arguments" in entry else shlex.split(entry["command"])
    if "-DRNQNX_ENABLE_DEV_SUPPORT=1" not in args:
        print(f"{target} is not built with RNQNX_ENABLE_DEV_SUPPORT=ON", file=sys.stderr)
        return 1
    if "-DRNQNX_ENABLE_WINDOW_CHROME=1" not in args:
        print(f"{target} is not built with RNQNX_ENABLE_WINDOW_CHROME=ON", file=sys.stderr)
        return 1
    out = []
    skip = False
    for arg in args:
        if skip:
            skip = False
            continue
        if arg in DROP_WITH_VALUE:
            skip = True
            continue
        if arg in DROP:
            continue
        out.append(FLIPS.get(arg, arg))
    out.append("-fsyntax-only")
    print("compiling main.cpp for", target, "with RNQNX_ENABLE_DEV_SUPPORT=1",
          "RNQNX_ENABLE_WINDOW_CHROME=0 RNQNX_ENABLE_WINDOW_API=0", flush=True)
    return subprocess.run(out, cwd=entry["directory"], check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
