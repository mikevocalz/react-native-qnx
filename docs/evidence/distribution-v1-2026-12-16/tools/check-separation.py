#!/usr/bin/env python3
"""Check that a staged Qt runtime comes from the public build and holds no QNX
SDP or evaluation-Qt payload.

Usage: check-separation.py <runtime> --public DIR... --sdp DIR... --eval-manifest FILE

Provenance: every regular runtime file must be byte-identical to a file in one
of the --public trees (this build's extracted public source and build trees).
Separation: an ELF file equal to any file under --sdp, or to any hash in the
evaluation runtime's manifest, fails. A text file equal to one there is listed
with its public origin and does not fail: identical upstream text (a GPL copy,
qmldir and qmltypes generated from the same archive) is not an SDP or
evaluation payload when this build produced or extracted it. Only the
evaluation manifest is read; no evaluation file is opened. Directories are
compared by content, hashing only files whose size equals a runtime file's.
"""
import argparse, hashlib, json, os, sys
from pathlib import Path


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def index(tops, sizes):
    found, scanned = {}, 0
    for top in tops:
        for parent, _, names in os.walk(top):
            for name in names:
                p = Path(parent) / name
                if p.is_symlink() or not p.is_file():
                    continue
                scanned += 1
                if p.stat().st_size in sizes:
                    found.setdefault(sha(p), []).append(str(p))
    return found, scanned


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('runtime', type=Path)
    ap.add_argument('--public', nargs='+', required=True)
    ap.add_argument('--sdp', nargs='+', required=True)
    ap.add_argument('--eval-manifest', required=True, type=Path)
    a = ap.parse_args()
    files = {p.relative_to(a.runtime).as_posix(): p for p in sorted(a.runtime.rglob('*'))
             if p.is_file() and not p.is_symlink()}
    # Reports written after staging are checked by verify-closure, not here.
    for name in ('SHA256SUMS', 'manifest.json', 'needed.json', 'licenses/THIRD_PARTY_ATTRIBUTIONS.txt'):
        files.pop(name, None)
    hashes = {rel: sha(p) for rel, p in files.items()}
    elf = {rel for rel, p in files.items() if p.read_bytes()[:4] == b'\x7fELF'}
    sizes = {p.stat().st_size for p in files.values()}
    public, n_public = index(a.public, sizes)
    sdp, n_sdp = index(a.sdp, sizes)
    evaluation = json.loads(a.eval_manifest.read_text())
    eval_hashes = {m['sha256'] for m in evaluation.values() if isinstance(m, dict) and 'sha256' in m}
    fails, notes = [], []
    for rel, digest in hashes.items():
        if digest not in public:
            fails.append(f'no public origin: {rel}')
        others = sdp.get(digest, []) + (['evaluation manifest'] if digest in eval_hashes else [])
        if not others:
            continue
        if rel in elf:
            fails.append(f'ELF {rel} equals {others}')
        else:
            notes.append(f'identical text {rel}: public origin {public.get(digest, ["none"])[0]}; also {", ".join(others)}')
    print(f'runtime: {len(files)} payload files ({len(elf)} ELF) checked')
    print(f'public trees: {n_public} files scanned; runtime files with a public origin: '
          f'{sum(1 for d in hashes.values() if d in public)} of {len(hashes)}')
    print(f'SDP and licence trees: {n_sdp} files scanned; evaluation manifest: {len(eval_hashes)} hashes')
    print(f'ELF files equal to an SDP or evaluation file: {sum(1 for f in fails if f.startswith("ELF"))}')
    for line in notes:
        print('NOTE', line)
    for line in fails:
        print('FAIL', line)
    print('RESULT', 'FAIL' if fails else 'PASS')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
