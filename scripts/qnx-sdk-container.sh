#!/usr/bin/env bash
# Check, restart or create the macOS QNX SDK build host (Colima VM + qnx805-build
# container). See docs/handoff/QNX_SDK_CONTAINER_MACOS.md.
#
# Subcommands:
#   status       Report each check as PASS or FAIL. Changes nothing.
#   start        Start a stopped Colima profile and a stopped container, then run
#                the same checks.
#   build-image  Build the host-tools image from tools/qnx-sdk-container/Dockerfile
#                (opt-in). The licensed QNX SDP is not part of the image.
#   create --sdp <dir> --work <dir> [--qnx-home <dir>]
#                Create the container from that image (building the image first
#                when it is not present), with the installed SDP mounted
#                read-only at /opt/qnx800, the workspace at /work and, when
#                given, <dir>/.qnx (the activated licence copy) at
#                /home/qnxbuild/.qnx. Then run the same checks.
#
# status and start never create anything. No subcommand creates or
# reconfigures a Colima profile, or removes or recreates a container or image;
# create refuses when the container already exists. Nothing prints addresses
# or keys.
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
profile="${COLIMA_PROFILE:-default}"
container="${QNX_SDK_CONTAINER:-qnx805-build}"
image="${QNX_SDK_IMAGE:-rnqnx-qnx-sdk-build:local}"
image_dir="${repo_root}/tools/qnx-sdk-container"
# The original container keeps the SDP under /work; a created one mounts it at
# /opt/qnx800. QNX_SDK_ENV_FILE selects one path explicitly.
if [[ -n "${QNX_SDK_ENV_FILE:-}" ]]; then
  sdp_envs=("${QNX_SDK_ENV_FILE}")
else
  sdp_envs=(/work/qnx800/qnxsdp-env.sh /opt/qnx800/qnxsdp-env.sh)
fi
failures=0
profile_ready=0
create_sdp=""
create_work=""
create_qnx_home=""

usage() {
  printf 'Usage: %s status|start|build-image\n' "${0##*/}" >&2
  printf '       %s create --sdp <dir> --work <dir> [--qnx-home <dir>]\n' "${0##*/}" >&2
  exit 2
}

pass() { printf 'PASS  %s\n' "$1"; }
fail() {
  printf 'FAIL  %s\n' "$1"
  failures=$((failures + 1))
}
die() {
  printf 'FAIL  %s\n' "$1"
  exit 1
}

colima_state() {
  # Prints Running, Stopped or missing for the profile.
  local line
  line="$(colima list 2>/dev/null | awk -v p="$profile" '$1 == p { print $2 }')"
  printf '%s\n' "${line:-missing}"
}

use_profile_socket() {
  local socket="${HOME}/.colima/${profile}/docker.sock"
  # Docker gives DOCKER_CONTEXT precedence over DOCKER_HOST. Keep every
  # inspect/start/exec on this profile; this does not change the parent shell.
  unset DOCKER_CONTEXT
  export DOCKER_HOST="unix://${socket}"
}

container_state() {
  docker inspect --format '{{.State.Status}}' "$container" 2>/dev/null || printf 'missing\n'
}

check_colima() {
  local state
  state="$(colima_state)"
  if [[ "$state" == "Running" ]]; then
    pass "colima profile '${profile}' is running"
  else
    fail "colima profile '${profile}' is ${state}"
  fi
}

check_container() {
  local state
  state="$(container_state)"
  if [[ "$state" == "running" ]]; then
    pass "container '${container}' is running"
  else
    fail "container '${container}' is ${state}"
  fi
}

check_sdp() {
  local env_file
  for env_file in "${sdp_envs[@]}"; do
    if docker exec "$container" test -f "$env_file" 2>/dev/null; then
      pass "${env_file} exists in the container"
      return
    fi
  done
  if ((${#sdp_envs[@]} == 1)); then
    fail "${sdp_envs[0]} not found in the container"
  else
    fail "no qnxsdp-env.sh at ${sdp_envs[*]} in the container"
  fi
}

run_checks() {
  check_colima
  if [[ "$(colima_state)" == "Running" ]]; then
    use_profile_socket
    check_container
    if [[ "$(container_state)" == "running" ]]; then
      check_sdp
    fi
  fi
}

start_profile() {
  # Sets profile_ready=1 when the profile runs afterwards. A failed
  # `colima start` exits the script with its status.
  profile_ready=0
  case "$(colima_state)" in
    Running) profile_ready=1 ;;
    Stopped)
      printf 'Starting colima profile %s (existing profile, saved settings)\n' "$profile"
      colima start --profile "$profile"
      profile_ready=1
      ;;
    *)
      # Starting a profile that does not exist would create one.
      fail "colima profile '${profile}' does not exist; this script does not create it"
      ;;
  esac
}

start_host() {
  local state
  start_profile
  ((profile_ready)) || return 0
  use_profile_socket
  state="$(container_state)"
  case "$state" in
    running) ;;
    exited | created)
      printf 'Starting container %s\n' "$container"
      docker start "$container" >/dev/null
      ;;
    *)
      fail "container '${container}' is ${state}; this script does not create it (see: create)"
      ;;
  esac
}

build_image() {
  [[ -f "${image_dir}/Dockerfile" ]] || die "${image_dir}/Dockerfile is missing"
  printf 'Building image %s from tools/qnx-sdk-container/Dockerfile (linux/amd64)\n' "$image"
  docker build --platform linux/amd64 --tag "$image" --file "${image_dir}/Dockerfile" "$image_dir"
}

# check_mount_dir <flag> <path>: an absolute, existing directory that a
# --mount option can carry.
check_mount_dir() {
  local flag="$1" dir="$2"
  [[ "$dir" == /* ]] || die "${flag} must be an absolute path"
  [[ "$dir" != *,* && "$dir" != *$'\n'* ]] || die "${flag} must not contain a comma or newline"
  [[ -d "$dir" ]] || die "${flag} ${dir} is not a directory"
}

parse_create() {
  while (($# > 0)); do
    case "$1" in
      --sdp | --work | --qnx-home)
        (($# >= 2)) || usage
        case "$1" in
          --sdp) create_sdp="$2" ;;
          --work) create_work="$2" ;;
          --qnx-home) create_qnx_home="$2" ;;
        esac
        shift 2
        ;;
      *) usage ;;
    esac
  done
  [[ -n "$create_sdp" && -n "$create_work" ]] || usage
  check_mount_dir --sdp "$create_sdp"
  [[ -f "${create_sdp}/qnxsdp-env.sh" ]] ||
    die "--sdp ${create_sdp} has no qnxsdp-env.sh; give the installed SDP root"
  check_mount_dir --work "$create_work"
  if [[ -n "$create_qnx_home" ]]; then
    check_mount_dir --qnx-home "$create_qnx_home"
    [[ -d "${create_qnx_home}/.qnx" ]] ||
      die "--qnx-home ${create_qnx_home} has no .qnx directory (see docs/packaging.md)"
  fi
}

create_container() {
  local state
  start_profile
  ((profile_ready)) || return 0
  use_profile_socket
  state="$(container_state)"
  if [[ "$state" != "missing" ]]; then
    fail "container '${container}' already exists (${state}); this script does not recreate or remove it"
    return
  fi
  if ! docker image inspect "$image" >/dev/null 2>&1; then
    build_image
  fi
  local mounts=(
    --mount "type=bind,source=${create_sdp},target=/opt/qnx800,readonly"
    --mount "type=bind,source=${create_work},target=/work"
  )
  if [[ -n "$create_qnx_home" ]]; then
    mounts+=(--mount "type=bind,source=${create_qnx_home}/.qnx,target=/home/qnxbuild/.qnx")
  fi
  printf 'Creating container %s from %s\n' "$container" "$image"
  docker run --detach --name "$container" --platform linux/amd64 --restart no \
    "${mounts[@]}" --workdir /work "$image" >/dev/null
}

main() {
  (($# >= 1)) || usage
  local command="$1"
  shift
  case "$command" in
    status | start | build-image) (($# == 0)) || usage ;;
    create) parse_create "$@" ;;
    *) usage ;;
  esac
  command -v colima >/dev/null 2>&1 || {
    printf 'FAIL  colima is not installed\n'
    exit 1
  }
  command -v docker >/dev/null 2>&1 || {
    printf 'FAIL  docker CLI is not installed\n'
    exit 1
  }
  case "$command" in
    status) ;;
    start) start_host ;;
    build-image)
      start_profile
      if ((profile_ready)); then
        use_profile_socket
        build_image
        printf 'Built image %s\n' "$image"
        exit 0
      fi
      ;;
    create) create_container ;;
  esac
  run_checks
  if ((failures > 0)); then
    printf '%d check(s) failed\n' "$failures"
    exit 1
  fi
  printf 'All checks passed\n'
}

main "$@"
