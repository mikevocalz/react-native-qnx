#!/usr/bin/env bash
set -euo pipefail

# scripts/bootstrap-host.sh
# Prepares the canonical x86-64 Ubuntu 24.04 build workstation with non-QNX dependencies.
# QNX SDP itself must be installed separately via QNX Software Center.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
REQUIRED_PNPM_VERSION="12.26.0"
MINIMUM_NODE_VERSION="26.0.0"
MINIMUM_CMAKE_VERSION="3.31.9"

version_at_least() {
  local current="$1"
  local minimum="$2"
  local current_parts
  local minimum_parts
  local index
  IFS='.' read -r -a current_parts <<< "${current}"
  IFS='.' read -r -a minimum_parts <<< "${minimum}"
  for index in 0 1 2 3; do
    local current_part=$((10#${current_parts[${index}]:-0}))
    local minimum_part=$((10#${minimum_parts[${index}]:-0}))
    if (( current_part > minimum_part )); then
      return 0
    fi
    if (( current_part < minimum_part )); then
      return 1
    fi
  done
  return 0
}

echo "Bootstrapping react-native-qnx build host..."
echo "Note: This script only installs freely redistributable tools."
echo "      Install QNX SDP 8.0 and QNX Software Center separately."

# Ubuntu 22.04 ships Ninja 1.10 and Python 3.10, below the floors that
# scripts/doctor.sh enforces (Ninja 1.11, Python 3.11). Stop before apt runs.
if [[ -r /etc/os-release ]]; then
  # shellcheck source=/dev/null
  . /etc/os-release
  if [[ "${ID:-}" == "ubuntu" ]] && ! version_at_least "${VERSION_ID:-0}" "24.04"; then
    echo "Ubuntu ${VERSION_ID} is not supported: its Ninja and Python are older than this repository needs."
    echo "Use Ubuntu 24.04 LTS x86-64, the canonical build host (QNX SDP 8.0.5 supports it)."
    exit 1
  fi
fi

if [[ "$(id -u)" -eq 0 ]]; then
  SUDO=""
else
  SUDO="sudo"
fi
APT="${SUDO:+${SUDO} }apt-get"

${APT} update
${APT} install -y \
  build-essential \
  ninja-build \
  git \
  curl \
  wget \
  python3 \
  python3-pip \
  python3-venv \
  pkg-config \
  clang \
  lld \
  zip \
  unzip \
  openssh-client \
  xz-utils

# CMake: Ubuntu 24.04 ships 3.28, below the floor. Install the official Kitware
# release into /opt and link it into /usr/local/bin, checking its SHA-256.
CMAKE_INSTALL_VERSION="3.31.9"
CMAKE_INSTALL_SHA256_X86_64="312d78e0b7c5c9b4a97a87a46c3e525aa84895fe8135c238c4616bba73dc9518"
cmake_ok() {
  command -v cmake >/dev/null 2>&1 || return 1
  local version
  version="$(cmake --version | head -n1 | grep -Eo '[0-9]+(\.[0-9]+)+' | head -n1)"
  [[ -n "${version}" ]] && version_at_least "${version}" "${MINIMUM_CMAKE_VERSION}"
}
if ! cmake_ok; then
  if [[ "$(uname -m)" != "x86_64" ]]; then
    echo "CMake ${MINIMUM_CMAKE_VERSION} or newer is required. Install it from https://cmake.org/download/ and rerun."
    exit 1
  fi
  echo "Installing CMake ${CMAKE_INSTALL_VERSION} from the Kitware release..."
  CMAKE_ARCHIVE="cmake-${CMAKE_INSTALL_VERSION}-linux-x86_64.tar.gz"
  CMAKE_TMP="$(mktemp -d)"
  curl -fsSL -o "${CMAKE_TMP}/${CMAKE_ARCHIVE}" \
    "https://github.com/Kitware/CMake/releases/download/v${CMAKE_INSTALL_VERSION}/${CMAKE_ARCHIVE}"
  echo "${CMAKE_INSTALL_SHA256_X86_64}  ${CMAKE_TMP}/${CMAKE_ARCHIVE}" | sha256sum -c -
  ${SUDO} tar -xzf "${CMAKE_TMP}/${CMAKE_ARCHIVE}" -C /opt
  rm -rf "${CMAKE_TMP}"
  for tool in cmake ctest cpack; do
    ${SUDO} ln -sf "/opt/cmake-${CMAKE_INSTALL_VERSION}-linux-x86_64/bin/${tool}" "/usr/local/bin/${tool}"
  done
  hash -r
fi
if ! cmake_ok; then
  echo "CMake on PATH is older than ${MINIMUM_CMAKE_VERSION}: $(command -v cmake)."
  echo "Put /usr/local/bin before it on PATH and rerun this script."
  exit 1
fi

# Node.js: the official nodejs.org tarball of the version CI pins
# (actions/setup-node node-version), checked against the SHA-256 that
# https://nodejs.org/dist/v26.14.0/SHASUMS256.txt lists for it, extracted into
# /usr/local. No third-party script is run.
NODE_INSTALL_VERSION="26.14.0"
NODE_INSTALL_SHA256_X64="9d71dc178e15eb59247e7acfc863b1ad501d0c8feffbec81ff775d43cfb0e8f1"
NODE_INSTALL_SHA256_ARM64="99064162db575e6a4cf77a6c34ea278b41d535808078766ec6ebd833915e872b"
node_ok() {
  command -v node >/dev/null 2>&1 &&
    version_at_least "$(node --version | sed 's/^v//')" "${MINIMUM_NODE_VERSION}"
}
if ! node_ok; then
  case "$(uname -m)" in
    x86_64) NODE_ARCH="x64" NODE_SHA256="${NODE_INSTALL_SHA256_X64}" ;;
    aarch64) NODE_ARCH="arm64" NODE_SHA256="${NODE_INSTALL_SHA256_ARM64}" ;;
    *)
      echo "Node.js ${MINIMUM_NODE_VERSION} or newer is required. Install it from https://nodejs.org/ and rerun."
      exit 1
      ;;
  esac
  echo "Installing Node.js ${NODE_INSTALL_VERSION} from nodejs.org..."
  NODE_DIST="node-v${NODE_INSTALL_VERSION}-linux-${NODE_ARCH}"
  NODE_TMP="$(mktemp -d)"
  curl -fsSL -o "${NODE_TMP}/${NODE_DIST}.tar.xz" \
    "https://nodejs.org/dist/v${NODE_INSTALL_VERSION}/${NODE_DIST}.tar.xz"
  echo "${NODE_SHA256}  ${NODE_TMP}/${NODE_DIST}.tar.xz" | sha256sum -c -
  # Only the install tree: the archive's README, LICENSE and CHANGELOG would
  # otherwise land directly in /usr/local.
  ${SUDO} tar -xJf "${NODE_TMP}/${NODE_DIST}.tar.xz" -C /usr/local \
    --strip-components=1 --no-same-owner \
    "${NODE_DIST}/bin" "${NODE_DIST}/include" "${NODE_DIST}/lib" "${NODE_DIST}/share"
  rm -rf "${NODE_TMP}"
  hash -r
fi
if ! node_ok; then
  echo "Node.js on PATH is older than ${MINIMUM_NODE_VERSION}: $(command -v node) ($(node --version 2>/dev/null || echo missing))."
  echo "Put /usr/local/bin before it on PATH and rerun this script."
  exit 1
fi

# pnpm: the exact version is part of the repository's reproducibility contract.
if ! command -v pnpm >/dev/null 2>&1 || [[ "$(pnpm --version)" != "${REQUIRED_PNPM_VERSION}" ]]; then
  echo "Installing pnpm ${REQUIRED_PNPM_VERSION}..."
  ${SUDO:+${SUDO} }npm install --global "pnpm@${REQUIRED_PNPM_VERSION}"
  # npm blocks pnpm's install script, which leaves a shell stub that programs
  # starting pnpm with spawnSync cannot execute (ENOEXEC). Run it once here.
  ${SUDO:+${SUDO} }node "$(npm root --global)/pnpm/install.js"
fi
if [[ "$(pnpm --version)" != "${REQUIRED_PNPM_VERSION}" ]]; then
  echo "pnpm must be exactly ${REQUIRED_PNPM_VERSION}."
  exit 1
fi

cd "${PROJECT_ROOT}"
pnpm install --frozen-lockfile

echo ""
echo "Host bootstrap complete."
echo "Next steps:"
echo "  1. Install QNX SDP 8.0.5 or newer through QNX Software Center and record its exact update/build."
echo "  2. Source the SDP environment script and export RNQNX_QNX_SDP_VERSION=<that update>."
echo "  3. Run ./scripts/doctor.sh"
