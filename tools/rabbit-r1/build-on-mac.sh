#!/usr/bin/env bash
# Cross-compile from any checkout using the existing Colima build host.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
bash "$root/scripts/qnx-sdk-container.sh" start
unset DOCKER_CONTEXT
export DOCKER_HOST="unix://$HOME/.colima/${COLIMA_PROFILE:-default}/docker.sock"
container=${QNX_SDK_CONTAINER:-qnx805-build}
# Prefer the documented SDK account when present. Restored containers can
# instead use their configured default account; never create or alter users.
run=(docker exec)
if [[ -n "${QNX_SDK_USER:-}" ]]; then
  run+=(--user "$QNX_SDK_USER")
elif docker exec "$container" id qnxbuild >/dev/null 2>&1; then
  run+=(--user qnxbuild)
fi
# Resolve HOME for the selected account rather than inheriting root's HOME.
selected_home=$("${run[@]}" "$container" sh -c 'getent passwd "$(id -u)" | cut -d: -f6')
[[ -n "$selected_home" ]] || { echo 'Selected SDK user has no home directory.' >&2; exit 1; }
run+=(-e "HOME=$selected_home")
printf 'SDK build user: %s\n' "$("${run[@]}" "$container" id -un)"
stage=$("${run[@]}" "$container" mktemp -d /tmp/rabbit-r1.XXXXXXXX)
[[ "$stage" =~ ^/tmp/rabbit-r1\.[a-zA-Z0-9]+$ ]]
trap '"${run[@]}" "$container" rm -rf -- "$stage"' EXIT
dest="$root/build/rabbit-r1"
mkdir -p "$dest"
out=$(mktemp -d "$dest/sdk.XXXXXXXX")
printf 'Local build record: %s\n' "$out"
# Transfer just the candidate sources. The checkout need not be bind-mounted.
tar -C "$root/tools/rabbit-r1/startup" -cf - Makefile board.h memory.c marker.c timer.c platform.c contract.c bsp_main.c link-startup.sh sdk-build.sh |
  "${run[@]}" -i "$container" tar -C "$stage" -xf -
tar -C "$root/tools/rabbit-r1" -cf - build-ifs.sh r1-minimal.build |
  "${run[@]}" -i "$container" tar -C "$stage" -xf -
git -C "$root" rev-parse HEAD >"$out/revision.txt"
git -C "$root" status --porcelain -- tools/rabbit-r1 scripts/qnx-sdk-container.sh >"$out/working-tree.txt"
"${run[@]}" -e "R1_BUILD_STARTUP=${R1_BUILD_STARTUP:-0}"   -e "R1_STARTUP_HEADERS=${R1_STARTUP_HEADERS:-}" \
  -e "R1_IMAGE_ADDRESS=${R1_IMAGE_ADDRESS:-}" \
  -e "R1_STARTUP_CONTRACT=${R1_STARTUP_CONTRACT:-}" -w "$stage" "$container" bash sdk-build.sh \
  "${QNX_SDK_ENV_FILE:-/work/qnx800/qnxsdp-env.sh}" "${R1_FDT_INCLUDE:-}" "${R1_BSP_ROOT:-}" \
  2>&1 | tee "$out/build.log"
docker cp "$container:$stage/objects/." "$out/"
printf 'QNX ARM64 startup objects and build record: %s\n' "$out"
