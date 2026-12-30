#!/usr/bin/env bash
# Fails unless every patch in patches/webgpu/dawn/ is applied to <dawn-src-dir>
# (fetch-dawn.sh applies them). The patches overlap, so each one is reversed in
# turn, newest first, against a scratch index. The source tree is not modified.
#   scripts/webgpu/check-dawn-patches.sh <dawn-src-dir>
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
src="${1:?usage: check-dawn-patches.sh <dawn-src-dir>}"
index="$(mktemp)"
trap 'rm -f "$index"' EXIT
export GIT_INDEX_FILE="$index"
git -C "$src" read-tree HEAD
git -C "$src" add -u
patches=("$here"/../../patches/webgpu/dawn/*.patch)
for ((i = ${#patches[@]} - 1; i >= 0; i--)); do
  if ! git -C "$src" apply --cached --reverse "${patches[i]}" 2>/dev/null; then
    echo "$(basename "${patches[i]}") is not applied to $src; run scripts/webgpu/fetch-dawn.sh on a fresh directory" >&2
    exit 2
  fi
done
