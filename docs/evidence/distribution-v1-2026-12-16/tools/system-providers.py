#!/usr/bin/env python3
"""Name the provider of every DT_NEEDED entry that the runtime does not ship.

Usage: system-providers.py <closure.json> <sdp-target-qnx-dir>

closure.json is verify-closure.py's report. For each library in
system_libraries_used, find a file of that name under aarch64le/lib or
aarch64le/usr/lib of the SDP target tree and print its path and SHA-256. A
library the SDP does not contain fails, so every dependency resolves either to
a shipped runtime file or to a named QNX SDP file that the board image carries.
"""
import hashlib, json, os, sys
from pathlib import Path


def main(closure, target):
    report = json.loads(Path(closure).read_text())
    used = report['system_libraries_used']
    target = Path(target)
    found = {}
    for sub in ('aarch64le/lib', 'aarch64le/usr/lib'):
        for parent, _, names in os.walk(target / sub):
            for name in sorted(names):
                if name in used and name not in found:
                    found[name] = Path(parent) / name
    consumers = {}
    for meta in report['files'].values():
        for lib in meta.get('needed', []):
            consumers[lib] = consumers.get(lib, 0) + 1
    fails = []
    for lib in sorted(used):
        p = found.get(lib)
        if p is None:
            fails.append(lib)
            print(f'{lib}\tNOT FOUND IN SDP')
            continue
        real = p.resolve()
        digest = hashlib.sha256(real.read_bytes()).hexdigest()
        link = f' -> {real.name}' if real != p else ''
        print(f'{lib}\tqnx800/target/qnx/{p.relative_to(target)}{link}\t{digest}\t'
              f'needed by {consumers.get(lib, 0)} staged ELF files')
    print('RESULT', 'FAIL' if fails else 'PASS',
          f'({len(used)} system libraries, {len(found)} found in the SDP)')
    return 1 if fails else 0


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
