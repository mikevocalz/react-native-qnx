#!/usr/bin/env bash
# Register this Mac as the self-hosted runner for the two QNX lanes
# (qnx-cross-build.yml and qnx-vm-validation.yml) and turn the lanes on.
#
# Usage:
#   scripts/ci/setup-self-hosted-runner.sh [--jobs N] [--dry-run]
#   scripts/ci/setup-self-hosted-runner.sh --service [--dry-run]
#   scripts/ci/setup-self-hosted-runner.sh --uninstall [--dry-run]
#
# Default mode runs in the foreground. Each pass registers an ephemeral
# runner, which takes one job and unregisters itself, then the loop registers
# the next one. Ctrl-C (or --jobs N reached) removes the runner and sets
# RNQNX_SELF_HOSTED back to false, so no job queues for a runner that is gone.
# --service registers one persistent runner and installs it as a LaunchAgent
# with the runner's own svc.sh. launchd may not execute files on an external
# volume such as /Volumes/QNX (macOS privacy protection), so --service needs
# RNQNX_RUNNER_ROOT on the internal disk and refuses otherwise. --uninstall
# removes the runner, the LaunchAgent, the install directory and the variable.
#
# The repository is public. Workflow files only run the QNX jobs for an
# owner-started dispatch or push on main or release/*, but a pull request
# from a fork can edit workflow files. So the runner also gets a job-started
# hook (hooks/job-started.sh in the install directory) that fails any job not
# meeting those rules before a single step runs. The hook lives on this Mac,
# outside the repository, where a pull request cannot change it.
#
# What the jobs use on this Mac:
#   - the Colima profile "default" and the qnx805-build container holding the
#     licensed SDP at /work/qnx800 (cross-build lane, via docker exec);
#   - qemu-system-aarch64 and the VM directory, default /Volumes/QNX/qnxvm
#     (VM lane, via scripts/validate-qnx-vm.sh).
#
# Environment overrides:
#   RNQNX_RUNNER_ROOT     install directory (default /Volumes/QNX/work/gh-runner)
#   RNQNX_RUNNER_VERSION  runner version without the v (default: latest release)
#   RNQNX_RUNNER_NAME     runner name (default rnqnx-qnx805-<short hostname>)
#   RNQNX_VM_DIR          VM directory checked by the preflight
#
# Needs: gh logged in as a repository admin, curl, shasum, tar, colima, docker.
set -euo pipefail

REPO="mikevocalz/react-native-qnx"
LABEL="rnqnx-qnx805"
VARIABLE="RNQNX_SELF_HOSTED"
ROOT="${RNQNX_RUNNER_ROOT:-/Volumes/QNX/work/gh-runner}"
RUNNER_DIR="${ROOT}/runner"
HOOK="${ROOT}/hooks/job-started.sh"
NAME="${RNQNX_RUNNER_NAME:-${LABEL}-$(hostname -s)}"
VM_DIR="${RNQNX_VM_DIR:-/Volumes/QNX/qnxvm}"
MARKER=".rnqnx-runner-root"
MIN_FREE_GIB=5
RUNNER_PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

mode=foreground
max_jobs=0
dry_run=0
variable_set=0

usage() {
  sed -n '2,14p' "$0" | sed 's/^# \{0,1\}//'
  exit 2
}

log() { printf '==> %s\n' "$*"; }
die() {
  printf 'ERROR: %s\n' "$*" >&2
  exit 1
}

# Prints the command in dry-run mode, runs it otherwise.
run() {
  if ((dry_run)); then
    printf '[dry-run] %s\n' "$*"
  else
    "$@"
  fi
}

parse_args() {
  while (($#)); do
    case "$1" in
      --service) mode=service ;;
      --uninstall) mode=uninstall ;;
      --jobs)
        [[ $# -ge 2 && "$2" =~ ^[1-9][0-9]*$ ]] || die "--jobs needs a positive number"
        max_jobs="$2"
        shift
        ;;
      --dry-run) dry_run=1 ;;
      -h | --help) usage ;;
      *) usage ;;
    esac
    shift
  done
}

preflight_common() {
  [[ "$(uname -s)" == Darwin && "$(uname -m)" == arm64 ]] ||
    die "run this on the Apple silicon Mac that hosts the qnx805-build container"
  [[ "$(id -u)" -ne 0 ]] || die "do not run as root; the runner and its LaunchAgent belong to your user"
  local tool
  for tool in gh curl shasum tar; do
    command -v "$tool" >/dev/null 2>&1 || die "$tool is not on PATH"
  done
  gh auth status >/dev/null 2>&1 || die "gh is not logged in (run: gh auth login)"
  local admin
  admin="$(gh api "repos/${REPO}" --jq .permissions.admin 2>/dev/null || true)"
  [[ "$admin" == true ]] || die "the gh account needs admin on ${REPO} to register runners and set variables"
}

preflight_install() {
  local tool
  for tool in colima docker; do
    command -v "$tool" >/dev/null 2>&1 || die "$tool is not on PATH"
  done
  mkdir -p "$(dirname "$ROOT")"
  local free_kib
  free_kib="$(df -Pk "$(dirname "$ROOT")" | awk 'NR == 2 { print $4 }')"
  ((free_kib >= MIN_FREE_GIB * 1024 * 1024)) ||
    die "less than ${MIN_FREE_GIB} GiB free under $(dirname "$ROOT")"

  log "Checking the SDK container"
  if ((dry_run)); then
    bash "${REPO_ROOT}/scripts/qnx-sdk-container.sh" status ||
      log "container checks failed; a real run starts it with scripts/qnx-sdk-container.sh start"
  else
    bash "${REPO_ROOT}/scripts/qnx-sdk-container.sh" start ||
      die "the qnx805-build container is not ready (see docs/handoff/QNX_SDK_CONTAINER_MACOS.md)"
  fi

  if [[ -x "${VM_DIR}/v1/run.sh" ]] && command -v qemu-system-aarch64 >/dev/null 2>&1; then
    log "VM lane prerequisites found (${VM_DIR}, qemu-system-aarch64)"
  else
    log "WARNING: ${VM_DIR}/v1/run.sh or qemu-system-aarch64 is missing; the VM lane will fail"
  fi
}

install_runner() {
  if [[ -x "${RUNNER_DIR}/config.sh" ]]; then
    log "Runner already unpacked in ${RUNNER_DIR}"
    return
  fi
  local version body asset url expected tmp actual
  version="${RNQNX_RUNNER_VERSION:-}"
  if [[ -z "$version" ]]; then
    version="$(gh api repos/actions/runner/releases/latest --jq .tag_name)"
    version="${version#v}"
  fi
  [[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "unexpected runner version: ${version}"
  asset="actions-runner-osx-arm64-${version}.tar.gz"
  url="https://github.com/actions/runner/releases/download/v${version}/${asset}"

  # The release notes carry one SHA-256 per platform between HTML markers.
  body="$(gh api "repos/actions/runner/releases/tags/v${version}" --jq .body)"
  expected="$(printf '%s\n' "$body" |
    sed -n 's/.*<!-- BEGIN SHA osx-arm64 -->\([0-9a-f]\{64\}\)<!-- END SHA osx-arm64 -->.*/\1/p' | head -n 1)"
  [[ -n "$expected" ]] || die "no osx-arm64 SHA-256 in the v${version} release notes"

  log "Installing runner ${version} into ${RUNNER_DIR}"
  if ((dry_run)); then
    printf '[dry-run] download %s, expect sha256 %s, unpack into %s\n' "$url" "$expected" "$RUNNER_DIR"
    return
  fi
  mkdir -p "$ROOT"
  touch "${ROOT}/${MARKER}"
  tmp="${ROOT}/${asset}"
  local staging="${RUNNER_DIR}.partial"
  rm -rf "$staging" "$tmp"
  curl -fsSL --retry 3 -o "$tmp" "$url" || {
    rm -f "$tmp"
    die "download failed: ${url}"
  }
  actual="$(shasum -a 256 "$tmp" | awk '{ print $1 }')"
  if [[ "$actual" != "$expected" ]]; then
    rm -f "$tmp"
    die "checksum mismatch for ${asset}: got ${actual}, want ${expected}"
  fi
  # Unpack beside the final directory and rename, so an interrupted run never
  # leaves a half-unpacked runner that looks installed.
  mkdir -p "$staging"
  tar -xzf "$tmp" -C "$staging" || {
    rm -rf "$staging" "$tmp"
    die "could not unpack ${asset}"
  }
  rm -f "$tmp"
  mv "$staging" "$RUNNER_DIR"
}

write_hook() {
  log "Writing the job-started hook ${HOOK}"
  if ((dry_run)); then
    return
  fi
  mkdir -p "$(dirname "$HOOK")"
  cat >"$HOOK" <<'HOOK_EOF'
#!/usr/bin/env bash
# Job-started hook for the rnqnx-qnx805 runner. A non-zero exit fails the job
# before any step runs. The rules match the job-level `if:` in
# qnx-cross-build.yml and qnx-vm-validation.yml; this copy cannot be edited by
# a pull request.
# Drop every inherited function and variable except the GITHUB_* values the
# checks read, then run again under /bin/bash -p, which does not import
# functions from the environment.
builtin unset -f builtin exec unset exit echo case 2>/dev/null || true
if [[ "${RNQNX_HOOK_CLEAN:-}" != 1 ]]; then
  builtin exec /usr/bin/env -i RNQNX_HOOK_CLEAN=1 PATH=/usr/bin:/bin \
    GITHUB_REPOSITORY="${GITHUB_REPOSITORY:-}" \
    GITHUB_REPOSITORY_OWNER="${GITHUB_REPOSITORY_OWNER:-}" \
    GITHUB_TRIGGERING_ACTOR="${GITHUB_TRIGGERING_ACTOR:-}" \
    GITHUB_EVENT_NAME="${GITHUB_EVENT_NAME:-}" \
    GITHUB_REF="${GITHUB_REF:-}" \
    GITHUB_WORKFLOW_REF="${GITHUB_WORKFLOW_REF:-}" \
    /bin/bash -p "${BASH_SOURCE[0]}"
fi
set -euo pipefail

deny() {
  echo "::error::rnqnx-qnx805 runner refused this job: $*"
  exit 1
}

[[ "${GITHUB_REPOSITORY:-}" == "mikevocalz/react-native-qnx" ]] ||
  deny "repository is '${GITHUB_REPOSITORY:-unset}'"
[[ "${GITHUB_REPOSITORY_OWNER:-}" == "mikevocalz" ]] ||
  deny "repository owner is '${GITHUB_REPOSITORY_OWNER:-unset}'"
[[ "${GITHUB_TRIGGERING_ACTOR:-}" == "mikevocalz" ]] ||
  deny "run was started by '${GITHUB_TRIGGERING_ACTOR:-unset}'"

case "${GITHUB_EVENT_NAME:-}" in
  workflow_dispatch | push) ;;
  *) deny "event is '${GITHUB_EVENT_NAME:-unset}' (only workflow_dispatch and push)" ;;
esac
case "${GITHUB_REF:-}" in
  refs/heads/main | refs/heads/release/*) ;;
  *) deny "ref is '${GITHUB_REF:-unset}' (only main and release/*)" ;;
esac

# For a reusable workflow this is the caller, so v1-candidate.yml is allowed.
workflow="${GITHUB_WORKFLOW_REF:-}"
case "${workflow%@*}" in
  mikevocalz/react-native-qnx/.github/workflows/qnx-cross-build.yml) ;;
  mikevocalz/react-native-qnx/.github/workflows/qnx-vm-validation.yml) ;;
  mikevocalz/react-native-qnx/.github/workflows/v1-candidate.yml) ;;
  *) deny "workflow '${workflow:-unset}' is not one of the QNX lanes" ;;
esac

echo "rnqnx-qnx805 runner accepted ${GITHUB_EVENT_NAME} on ${GITHUB_REF} by ${GITHUB_TRIGGERING_ACTOR} (${workflow})"
HOOK_EOF
  chmod 0755 "$HOOK"
}

registration_token() {
  gh api -X POST "repos/${REPO}/actions/runners/registration-token" --jq .token
}

remove_token() {
  gh api -X POST "repos/${REPO}/actions/runners/remove-token" --jq .token
}

configure_runner() {
  local ephemeral="$1" token
  local args=(--unattended --url "https://github.com/${REPO}" --name "$NAME"
    --labels "$LABEL" --work _work --replace --disableupdate)
  ((ephemeral)) && args+=(--ephemeral)
  # A finished ephemeral job normally clears its own registration. Clear any
  # leftover before registering again.
  unconfigure_runner
  log "Registering runner ${NAME} with labels self-hosted, macOS, ARM64, ${LABEL}"
  if ((dry_run)); then
    printf '[dry-run] (cd %s && ./config.sh %s)\n' "$RUNNER_DIR" "${args[*]}"
    return
  fi
  token="$(registration_token)"
  # The runner reads ACTIONS_RUNNER_INPUT_<OPTION> for any option, which keeps
  # the token out of the process list.
  (cd "$RUNNER_DIR" && ACTIONS_RUNNER_INPUT_TOKEN="$token" ./config.sh "${args[@]}")
  # config.sh writes .path and .env from the current shell. Pin both so jobs
  # see Homebrew's docker and colima and always run the hook.
  printf '%s\n' "$RUNNER_PATH" >"${RUNNER_DIR}/.path"
  {
    printf 'LANG=en_US.UTF-8\n'
    printf 'ACTIONS_RUNNER_HOOK_JOB_STARTED=%s\n' "$HOOK"
  } >"${RUNNER_DIR}/.env"
}

unconfigure_runner() {
  [[ -f "${RUNNER_DIR}/.runner" ]] || return 0
  log "Removing runner registration ${NAME}"
  if ((dry_run)); then
    printf '[dry-run] (cd %s && ./config.sh remove)\n' "$RUNNER_DIR"
    return
  fi
  local token
  token="$(remove_token)"
  if ! (cd "$RUNNER_DIR" && ACTIONS_RUNNER_INPUT_TOKEN="$token" ./config.sh remove); then
    # The server side may already be gone (an ephemeral runner unregisters
    # itself). Drop the local files and any registration left under this name.
    log "WARNING: config.sh remove failed; clearing local files and stale registrations"
    (cd "$RUNNER_DIR" && ./config.sh remove --local) || true
    delete_stale_registrations
  fi
}

delete_stale_registrations() {
  local ids id
  ids="$(gh api "repos/${REPO}/actions/runners" --paginate \
    --jq ".runners[] | select(.name == \"${NAME}\") | .id")"
  for id in $ids; do
    run gh api -X DELETE "repos/${REPO}/actions/runners/${id}"
  done
}

set_variable() {
  log "Setting ${VARIABLE}=$1"
  run gh variable set "$VARIABLE" --body "$1" --repo "$REPO"
}

foreground_cleanup() {
  local status=$?
  trap - EXIT INT TERM
  unconfigure_runner || true
  if ((variable_set)); then
    set_variable false || true
  fi
  exit "$status"
}

run_foreground() {
  local jobs=0
  trap foreground_cleanup EXIT
  trap 'exit 130' INT TERM
  while :; do
    configure_runner 1
    if ((!variable_set)); then
      set_variable true
      variable_set=1
    fi
    log "Waiting for a job (Ctrl-C to stop and turn the QNX lanes off)"
    if ((dry_run)); then
      printf '[dry-run] (cd %s && ./run.sh)\n' "$RUNNER_DIR"
      break
    fi
    (cd "$RUNNER_DIR" && ./run.sh) || log "run.sh exited with status $?"
    jobs=$((jobs + 1))
    if ((max_jobs > 0 && jobs >= max_jobs)); then
      log "Finished ${jobs} job(s)"
      break
    fi
  done
}

# A LaunchAgent started by launchd cannot execute runsvc.sh from an external
# volume: macOS privacy protection (TCC) answers "Operation not permitted"
# and the agent exits at once. Refuse that layout before installing anything.
check_service_root() {
  local parent
  mkdir -p "$(dirname "$ROOT")"
  parent="$(cd "$(dirname "$ROOT")" && pwd -P)"
  case "${parent}/" in
    /Volumes/*)
      die "--service cannot run from ${ROOT}: launchd may not execute files on an external volume (runsvc.sh fails with 'Operation not permitted'). Run without --service to keep the runner in the foreground, or set RNQNX_RUNNER_ROOT to a directory on the internal disk with ${MIN_FREE_GIB} GiB free."
      ;;
  esac
}

runner_status() {
  gh api "repos/${REPO}/actions/runners" --paginate \
    --jq ".runners[] | select(.name == \"${NAME}\") | .status" 2>/dev/null | head -n 1
}

run_service() {
  configure_runner 0
  log "Installing the LaunchAgent"
  if ((dry_run)); then
    printf '[dry-run] (cd %s && ./svc.sh install && ./svc.sh start)\n' "$RUNNER_DIR"
    set_variable true
    return
  fi
  (cd "$RUNNER_DIR" && ./svc.sh install && ./svc.sh start)
  # svc.sh start returns once launchd accepts the agent, not once the runner
  # connects. Wait for GitHub to report it online before turning the lanes on.
  local tries=0
  until [[ "$(runner_status)" == online ]]; do
    tries=$((tries + 1))
    if ((tries > 12)); then
      log "Runner ${NAME} did not come online within 60 seconds. Service log:"
      tail -n 20 "${HOME}"/Library/Logs/actions.runner.*/stderr.log 2>/dev/null || true
      (cd "$RUNNER_DIR" && ./svc.sh stop; ./svc.sh uninstall) || true
      die "the LaunchAgent did not start; the lanes stay off"
    fi
    sleep 5
  done
  set_variable true
  log "Runner ${NAME} runs as a LaunchAgent. Remove it with: $0 --uninstall"
}

uninstall() {
  if [[ -x "${RUNNER_DIR}/svc.sh" && -f "${RUNNER_DIR}/.service" ]]; then
    log "Stopping and removing the LaunchAgent"
    run bash -c "cd '${RUNNER_DIR}' && ./svc.sh stop; ./svc.sh uninstall"
  fi
  unconfigure_runner || true
  delete_stale_registrations || log "WARNING: could not list or delete runner registrations"
  log "Deleting ${VARIABLE}"
  if gh variable list --repo "$REPO" --json name --jq '.[].name' | grep -qx "$VARIABLE"; then
    run gh variable delete "$VARIABLE" --repo "$REPO" || log "WARNING: could not delete ${VARIABLE}"
  fi
  if [[ -d "$ROOT" ]]; then
    # Only delete a directory this script created, which carries the marker.
    if [[ -f "${ROOT}/${MARKER}" ]]; then
      log "Deleting ${ROOT}"
      run rm -rf "$ROOT"
    else
      log "WARNING: ${ROOT} has no ${MARKER} marker; not deleting it"
    fi
  fi
  log "Uninstalled. The QNX lanes skip again."
}

main() {
  parse_args "$@"
  preflight_common
  case "$mode" in
    uninstall)
      uninstall
      ;;
    foreground | service)
      [[ "$mode" == service ]] && check_service_root
      preflight_install
      install_runner
      write_hook
      if [[ "$mode" == service ]]; then
        run_service
      else
        run_foreground
      fi
      ;;
  esac
}

main "$@"
