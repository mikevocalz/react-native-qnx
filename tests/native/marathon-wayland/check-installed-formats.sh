#!/usr/bin/env bash
# Run only on a disposable Linux CI worker using the repository's real host.
# This qualifies the package format and generic Wayland, not MarathonOS.
set -euo pipefail
if [[ ${GITHUB_ACTIONS:-} != true || ${RUNNER_ENVIRONMENT:-} != github-hosted ]]; then
  echo "Run this install/uninstall test only on a disposable GitHub-hosted worker" >&2
  exit 2
fi
if [[ $# != 4 ]]; then
  echo "usage: $0 <prepared-project> <host> <evidence-dir> <wayland-socket>" >&2
  exit 2
fi
project=$(realpath "$1")
host=$(realpath "$2")
evidence=$(realpath "$3")
socket=$4
app_id=org.rnqnx.marathon.playground
package_name=rnqnx-org.rnqnx.marathon.playground
runtime=org.kde.Platform//6.12
rpm_root=/usr/lib/rnqnx/$app_id
export WAYLAND_DISPLAY="$socket" WAYLAND_DEBUG=client QT_QPA_PLATFORM=wayland
export QT_QUICK_BACKEND=software QSG_RHI_BACKEND=software
work=$(mktemp -d)
rpm_installed=0
flatpak_installed=0
cleanup() {
  if (( flatpak_installed )); then
    flatpak kill "$app_id" 2>/dev/null || true
    flatpak uninstall --user --noninteractive --delete-data "$app_id" || true
  fi
  if (( rpm_installed )); then
    sudo rpm -e --nodeps "$package_name" || true
  fi
  rm -rf "$work"
}
trap cleanup EXIT
check_log() {
  local name=$1
  python3 tests/native/marathon-wayland/check-wayland-client-log.py "$evidence/$name-client.log"
  if grep -E 'RNQNX_PLAYGROUND_(PREFLIGHT|BUNDLE|RENDER)_FAILED|Unable to find component' \
      "$evidence/$name-host.log" "$evidence/$name-client.log"; then
    return 1
  fi
}
check_png() {
  python3 - "$1" <<'PY'
import struct
import sys
from pathlib import Path

data = Path(sys.argv[1]).read_bytes()
assert data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR", "not a PNG"
width, height = struct.unpack(">II", data[16:24])
assert width > 0 and height > 0 and len(data) > 100, "empty frame"
print(f"captured {width}x{height} frame")
PY
}
run_launcher() {
  local name=$1 status=0
  shift
  timeout --kill-after=5s 12s "$@" \
    > "$evidence/$name-host.log" 2> "$evidence/$name-client.log" || status=$?
  # The interactive launcher is expected to keep running until the watchdog.
  if [[ $status != 124 ]]; then
    cat "$evidence/$name-host.log" "$evidence/$name-client.log"
    return 1
  fi
  check_log "$name"
}

cat /etc/os-release > "$evidence/package-host-os.txt"
sha256sum "$host" "$project/build/marathon/app.bundle.js" > "$evidence/package-inputs.sha256"
node scripts/package-marathon-deb.mjs "$project" "$host" 0.0.1 "$work/smoke.rpm"
rpm -qp --requires "$work/smoke.rpm" > "$evidence/rpm-requires.txt"
# This worker is Ubuntu, with the Qt dependencies installed by apt/AQT, not
# recorded in RPM's database. Install the actual RPM, verify library resolution
# separately, and explicitly do not claim a Fedora dependency-solver result.
if sudo rpm -q "$package_name"; then
  echo "Refusing to overwrite an installed package" >&2; exit 1
fi
rpm_installed=1
sudo rpm -i --nodeps "$work/smoke.rpm"
sudo rpm -q "$package_name" > "$evidence/rpm-installed.txt"
sudo rpm -V --nodeps "$package_name"
ldd "$rpm_root/host" > "$evidence/rpm-ldd.txt"
if grep -F 'not found' "$evidence/rpm-ldd.txt"; then exit 1; fi
run_launcher rpm-wayland sh "$rpm_root/launch"
timeout 120 "$rpm_root/host" --app-id "$app_id" --app-name 'React Native Marathon' \
  --component-name RNQnxPlayground --bundle "$rpm_root/app.bundle.js" \
  --window-icon "$rpm_root/icons/icon-128.png" --screenshot "$evidence/rpm-wayland.png" \
  > "$evidence/rpm-frame-host.log" 2> "$evidence/rpm-frame-client.log"
check_log rpm-frame
check_png "$evidence/rpm-wayland.png"
sudo rpm -e --nodeps "$package_name"
rpm_installed=0
if sudo rpm -q "$package_name"; then exit 1; fi
test ! -e "$rpm_root/launch"

# The application must run in a real, installed KDE/Qt runtime. Never grant
# host filesystem or network access to paper over an ABI mismatch.
flatpak remote-add --user --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user --noninteractive flathub "$runtime"
flatpak info --user --show-commit "$runtime" > "$evidence/flatpak-runtime-commit.txt"
# Hermes and JSI are built alongside the host, not provided by KDE Platform.
# Copy only that exact pair and their open-source notices into the app.
native_runtime="$work/native-runtime"
mkdir -m 700 "$native_runtime"
host_build=$(dirname "$(dirname "$host")")
install -m 644 "$host_build/hermes/lib/libhermesvm.so" "$native_runtime/libhermesvm.so"
install -m 644 "$host_build/hermes/jsi/libjsi.so" "$native_runtime/libjsi.so"
install -m 644 "$host_build/_deps/rnqnx_hermes-src/LICENSE" "$native_runtime/Hermes-LICENSE"
install -m 644 node_modules/react-native/LICENSE "$native_runtime/ReactNative-JSI-LICENSE"
(cd "$native_runtime" && sha256sum libhermesvm.so libjsi.so *-LICENSE) > "$evidence/flatpak-native-runtime.sha256"
RNQNX_FLATPAK_NATIVE_RUNTIME="$native_runtime" RNQNX_FLATPAK_RUNTIME=org.kde.Platform/6.12 \
  node scripts/package-marathon-deb.mjs "$project" "$host" 0.0.1 "$work/smoke.flatpak"
if flatpak info --user --show-ref "$app_id"; then
  echo "Refusing to overwrite an installed Flatpak" >&2; exit 1
fi
flatpak_installed=1
flatpak install --user --noninteractive --bundle "$work/smoke.flatpak"
flatpak info --user --show-permissions "$app_id" > "$evidence/flatpak-permissions.txt"
# The unfiltered `flatpak info` aborts in flatpak_run (assertion on a bundle
# without appdata) on the hosted flatpak; the ref and commit are what the
# evidence needs.
{
  flatpak info --user --show-ref "$app_id"
  flatpak info --user --show-commit "$app_id"
  flatpak info --user --show-location "$app_id"
} > "$evidence/flatpak-installed.txt"
cat "$evidence/flatpak-permissions.txt"
python3 - "$evidence/flatpak-permissions.txt" <<'PYTHON'
import configparser
import sys

metadata = configparser.ConfigParser(interpolation=None)
metadata.read(sys.argv[1])
context = metadata["Context"]
items = lambda key: set(filter(None, context.get(key, "").split(";")))
assert items("sockets") == {"wayland"}, "unexpected socket permissions"
assert items("devices") == {"dri"}, "unexpected device permissions"
assert not items("shared"), "unexpected shared namespaces"
# org.kde.Platform declares this read-only grant itself; the app adds none.
assert items("filesystems") <= {"xdg-config/kdeglobals:ro"}, "unexpected filesystem permissions"
PYTHON
# LeakSanitizer traces the process with ptrace, which the sandbox forbids, so it
# aborts the ASan host on exit. The unsandboxed deb and rpm runs still check leaks.
fp_env=(--env=QT_QPA_PLATFORM=wayland --env=QT_QUICK_BACKEND=software
        --env=QSG_RHI_BACKEND=software --env=WAYLAND_DEBUG=client
        --env=ASAN_OPTIONS=detect_leaks=0)
run_launcher flatpak-wayland flatpak run "${fp_env[@]}" "$app_id"
flatpak kill "$app_id" 2>/dev/null || true
timeout 120 flatpak run "${fp_env[@]}" --command=/app/host "$app_id" \
  --app-id "$app_id" --app-name 'React Native Marathon' \
  --component-name RNQnxPlayground --bundle /app/app.bundle.js \
  --window-icon /app/icons/icon-128.png --screenshot /var/data/rnqnx-proof.png \
  > "$evidence/flatpak-frame-host.log" 2> "$evidence/flatpak-frame-client.log"
check_log flatpak-frame
cp "$HOME/.var/app/$app_id/data/rnqnx-proof.png" "$evidence/flatpak-wayland.png"
check_png "$evidence/flatpak-wayland.png"
flatpak uninstall --user --noninteractive --delete-data "$app_id"
flatpak_installed=0
if flatpak info --user --show-ref "$app_id"; then exit 1; fi
# The sandbox's supervisor can outlive a killed `flatpak run` for a moment; give
# it a bounded time to exit rather than asserting on the first listing.
flatpak kill "$app_id" 2>/dev/null || true
for _ in $(seq 1 20); do
  flatpak ps --columns=application > "$evidence/flatpak-instances-after.txt"
  grep -Fxq "$app_id" "$evidence/flatpak-instances-after.txt" || break
  sleep 0.5
done
if grep -Fx "$app_id" "$evidence/flatpak-instances-after.txt"; then exit 1; fi
sha256sum "$evidence/rpm-wayland.png" "$evidence/flatpak-wayland.png" >> "$evidence/SHA256SUMS"
