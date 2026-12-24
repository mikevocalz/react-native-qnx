# Linux x86-64 build host for react-native-qnx QNX cross-builds.
#
# Holds only freely redistributable host tools at pinned versions. The QNX SDP
# is licensed and is never copied into this image: the container mounts an
# installed SDP read-only at /opt/qnx800 and the build shell sources
# /opt/qnx800/qnxsdp-env.sh. The activated licence (~/.qnx) is mounted the same
# way, from a copy the licence holder controls (docs/packaging.md).
#
# Build and create with scripts/qnx-sdk-container.sh (build-image, create), or:
#
#   docker build --platform linux/amd64 -t rnqnx-qnx-sdk-build:local tools/qnx-sdk-container
#
# Versions match the repository's pins: CMake and Node.js as CI installs them
# (pip cmake==3.31.10, actions/setup-node 26.14.0), pnpm from package.json
# "packageManager". Each download is checked against a SHA-256 taken from the
# publisher:
#   https://github.com/Kitware/CMake/releases/download/v3.31.10/cmake-3.31.10-SHA-256.txt
#   https://nodejs.org/dist/v26.14.0/SHASUMS256.txt
#   https://registry.npmjs.org/@pnpm/exe.linux-x64/12.26.0 (dist.integrity
#   sha512-MZiMSTkC8buH3EGfkDootc2WvE/5tUzXhrM6hVcCgDWS7WbU7AefjLAp7hEjBw74E88JXglp7d+A0BSbRt91yA==,
#   the SHA-256 below is of that same verified tarball)
#
# The base is the ubuntu:24.04 multi-platform index digest read from Docker
# Hub on 2026-12-21. Ubuntu packages come from the 24.04 archive at build time.

FROM ubuntu:24.04@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09

ARG CMAKE_VERSION=3.31.10
ARG CMAKE_SHA256=3cb3dd247b6a1de2d0f4b20c6fd4326c9024e894cebc9dc8699758887e566ca7
ARG NODE_VERSION=26.14.0
ARG NODE_SHA256=9d71dc178e15eb59247e7acfc863b1ad501d0c8feffbec81ff775d43cfb0e8f1
ARG PNPM_VERSION=12.26.0
ARG PNPM_SHA256=672f6842cc67f2141b1d452f456d8dcb262d091e4671afaa3c612667806e54ce
# Match the owner of the bind-mounted workspace on a Linux host.
ARG BUILD_UID=1001
ARG BUILD_GID=1001

LABEL org.opencontainers.image.title="react-native-qnx QNX SDK build host" \
      org.opencontainers.image.description="Host tools for QNX SDP 8.0.5 cross-builds. The licensed SDP is mounted at run time, not included." \
      org.opencontainers.image.source="https://github.com/mikevocalz/react-native-qnx" \
      org.opencontainers.image.licenses="MIT" \
      org.opencontainers.image.base.name="docker.io/library/ubuntu:24.04" \
      org.opencontainers.image.base.digest="sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09" \
      org.react-native-qnx.sdp-env="/opt/qnx800/qnxsdp-env.sh"

SHELL ["/bin/bash", "-o", "pipefail", "-c"]

# The QNX SDP host tools are x86-64 Linux binaries.
RUN if [ "$(dpkg --print-architecture)" != amd64 ]; then \
      echo "Build this image with --platform linux/amd64: QNX SDP 8.0 host tools are x86-64 Linux binaries." >&2; \
      exit 1; \
    fi

# The scripts/bootstrap-host.sh package set (the documented Ubuntu 24.04 host),
# plus ca-certificates and xz-utils for the downloads below. Not pinned to
# package versions: the 24.04 archive replaces them with security updates.
# hadolint ignore=DL3008
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential \
      ca-certificates \
      clang \
      curl \
      git \
      lld \
      ninja-build \
      openssh-client \
      pkg-config \
      python3 \
      python3-pip \
      python3-venv \
      unzip \
      xz-utils \
      zip \
 && rm -rf /var/lib/apt/lists/*

# CMake: Ubuntu 24.04 ships 3.28, below CMakePresets.json's 3.31.9 minimum.
RUN curl -fsSL -o /tmp/cmake.tar.gz \
      "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-x86_64.tar.gz" \
 && echo "${CMAKE_SHA256}  /tmp/cmake.tar.gz" | sha256sum -c - \
 && tar -xzf /tmp/cmake.tar.gz -C /opt --no-same-owner \
 && for tool in cmake ctest cpack; do \
      ln -s "/opt/cmake-${CMAKE_VERSION}-linux-x86_64/bin/${tool}" "/usr/local/bin/${tool}"; \
    done \
 && rm /tmp/cmake.tar.gz

# Node.js into /usr/local, so npm's global prefix is on PATH.
RUN dist="node-v${NODE_VERSION}-linux-x64" \
 && curl -fsSL -o /tmp/node.tar.xz "https://nodejs.org/dist/v${NODE_VERSION}/${dist}.tar.xz" \
 && echo "${NODE_SHA256}  /tmp/node.tar.xz" | sha256sum -c - \
 && tar -xJf /tmp/node.tar.xz -C /usr/local --strip-components=1 --no-same-owner \
      "${dist}/bin" "${dist}/include" "${dist}/lib" "${dist}/share" \
 && rm /tmp/node.tar.xz

# pnpm's standalone native binary (the package its npm wrapper installs), so no
# lifecycle script or unpinned optional dependency is fetched.
RUN curl -fsSL -o /tmp/pnpm.tgz \
      "https://registry.npmjs.org/@pnpm/exe.linux-x64/-/exe.linux-x64-${PNPM_VERSION}.tgz" \
 && echo "${PNPM_SHA256}  /tmp/pnpm.tgz" | sha256sum -c - \
 && tar -xzf /tmp/pnpm.tgz -C /tmp --no-same-owner package/pnpm \
 && install -m 0755 /tmp/package/pnpm /usr/local/bin/pnpm \
 && rm -rf /tmp/pnpm.tgz /tmp/package

# Fail the build, not a later QNX build, when a pin does not hold.
RUN test "$(node --version)" = "v${NODE_VERSION}" \
 && test "$(pnpm --version)" = "${PNPM_VERSION}" \
 && test "$(cmake --version | sed -n 1p)" = "cmake version ${CMAKE_VERSION}" \
 && ninja --version \
 && python3 --version

# The non-root build user from docs/handoff/QNX_SDK_CONTAINER_MACOS.md. The
# mount points exist so a read-only SDP mount needs no write here.
RUN groupadd --gid "${BUILD_GID}" qnxbuild \
 && useradd --uid "${BUILD_UID}" --gid "${BUILD_GID}" --create-home --shell /bin/bash qnxbuild \
 && mkdir -p /opt/qnx800 /work /home/qnxbuild/.qnx \
 && chown qnxbuild:qnxbuild /work /home/qnxbuild/.qnx

# Login shells (bash -l) source the mounted SDP environment when it is present.
# The single quotes are deliberate: the variables expand when the shell starts.
ENV QNX_SDP_ENV=/opt/qnx800/qnxsdp-env.sh
# hadolint ignore=SC2016
RUN printf '%s\n' \
      '# react-native-qnx: load the mounted QNX SDP, if any.' \
      'if [ -z "${QNX_HOST:-}" ] && [ -f "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}" ]; then' \
      '  . "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}"' \
      'fi' > /etc/profile.d/rnqnx-qnx-sdp.sh

# qnxbuild, by number so the runtime does not need the image's passwd file.
USER ${BUILD_UID}:${BUILD_GID}
WORKDIR /work
CMD ["sleep", "infinity"]
