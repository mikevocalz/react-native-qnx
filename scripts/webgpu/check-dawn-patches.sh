#!/usr/bin/env bash
# Fails unless every patch in patches/webgpu/dawn/ is applied to <dawn-src-dir>
# (fetch-dawn.sh applies them). Checks each patch in reverse without changing the tree.
#   scripts/webgpu/check-dawn-patches.sh <dawn-src-dir>
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
src="${1:?usage: check-dawn-patches.sh <dawn-src-dir>}"
for patch in "$here"/../../patches/webgpu/dawn/*.patch; do
  if ! git -C "$src" apply --reverse --check "$patch" 2>/dev/null; then
    echo "$(basename "$patch") is not applied to $src; run scripts/webgpu/fetch-dawn.sh on a fresh directory" >&2
    exit 2
  fi
done
