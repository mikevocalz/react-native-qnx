#!/usr/bin/env bash
# Cross-builds VisionCamera's nitrogen C++ output (native/vision-camera-qnx)
# with QNX SDP 8.0 qcc for aarch64, links it with rnqnx_nitro_core into
# rnqnx_nitro_package_link_test, and checks the result is an AArch64 QNX ELF.
#
#   scripts/qnx-nitro-package-cross.sh --sdp <sdp dir> \
#     --licence-from <container> --variant <nitro-qnx-variant output> [--out <dir>]
#
# --licence-from names a running container whose /root/.qnx/license/ holds an
# activated licence. The script streams that directory straight into a
# throwaway container from qnx805-img:latest (docs/packaging.md, "Supplying the
# QNX licence to a clean build container"), so no copy lands on the host. It
# only reads the source container. The copy stays writable: qcc updates the
# licence directory and refuses a read-only one with "You don't have a valid
# license". The throwaway container, and the copy with it, is removed on exit.
#
# The build uses the app's QNX toolchain (vnext/cmake/qnx-aarch64le.toolchain.cmake),
# so the package code gets the same -O2 flags and GCC 12 warning demotions as
# the shipped app.
# Generate --variant on the host first:
#   node scripts/fetch-nitro-package-sources.mjs \
#     --manifest native/vision-camera-qnx/upstream.json --out build/nitro-packages
#   node scripts/nitro-qnx-variant.mjs \
#     --package build/nitro-packages/react-native-vision-camera \
#     --config native/vision-camera-qnx/qnx-nitro.json \
#     --resolve react-native-nitro-image=build/nitro-packages/react-native-nitro-image \
#     --out build/vc-variant
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image="${QNX_CROSS_IMAGE:-qnx805-img:latest}"
sdp="" licence_from="" variant="" out="${repo_root}/build/qnx-nitro-package"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --sdp) sdp="$2"; shift 2 ;;
    --licence-from) licence_from="$2"; shift 2 ;;
    --variant) variant="$2"; shift 2 ;;
    --out) out="$2"; shift 2 ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
  esac
done
[[ -f "${sdp}/qnx800/qnxsdp-env.sh" ]] || { echo "--sdp must contain qnx800/qnxsdp-env.sh" >&2; exit 2; }
[[ -n "${licence_from}" ]] || { echo "--licence-from must name a container" >&2; exit 2; }
[[ -f "${variant}/qnx-variant.json" ]] || { echo "--variant must hold nitro-qnx-variant output" >&2; exit 2; }

container="rnqnx-nitro-package-cross-$$"
cleanup() { docker rm -f "${container}" >/dev/null 2>&1 || true; }
trap cleanup EXIT
mkdir -p "${out}"

docker run -d --name "${container}" --platform linux/amd64 --entrypoint sleep \
  -v "${sdp}:/work:ro" "${image}" 3600 >/dev/null
docker exec "${container}" mkdir -p /root/.qnx
docker cp "${licence_from}:/root/.qnx/license" - | docker cp - "${container}:/root/.qnx/"

# Only the files the package lane reads, with symlinked node_modules resolved.
# COPYFILE_DISABLE keeps macOS AppleDouble (._*) files out of the stream.
(
  cd "${repo_root}"
  COPYFILE_DISABLE=1 tar -chf - \
    tests/native/nitro-package-host native/vision-camera-qnx cmake vnext/cmake \
    packages/qnx-nitro-runtime/cpp \
    node_modules/nitro-core/native node_modules/react-native-nitro-modules/include \
    node_modules/react-native/ReactCommon/jsi
) | docker exec -i "${container}" sh -c 'mkdir -p /src/repo && tar -xf - -C /src/repo'
(cd "${variant}" && COPYFILE_DISABLE=1 tar -cf - .) |
  docker exec -i "${container}" sh -c 'mkdir -p /src/variant && tar -xf - -C /src/variant'

docker exec "${container}" bash -c '
  set -euo pipefail
  source /work/qnx800/qnxsdp-env.sh >/dev/null
  qcc -V 2>&1 | head -3
  cd /src/repo
  cmake -S tests/native/nitro-package-host -B /b -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE=/src/repo/vnext/cmake/qnx-aarch64le.toolchain.cmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DRNQNX_NITRO_VARIANT_DIR_VisionCamera=/src/variant
  cmake --build /b
  ntoaarch64-readelf -h /b/rnqnx_nitro_package_link_test | grep -E "Class|Machine|Type"
' 2>&1 | tee "${out}/cross-build.log"

docker cp "${container}:/b/rnqnx_nitro_package_link_test" "${out}/"
echo "qnx-nitro-package-cross: ${out}/rnqnx_nitro_package_link_test (aarch64, not run)"
