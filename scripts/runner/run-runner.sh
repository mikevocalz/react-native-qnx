#!/bin/sh
# Launcher for the prebuilt React Native QNX development runner. It is packed
# into the runner archive next to rnqnx-host; `rnqnx runner install` puts both
# on the board and `rnqnx project dev --runner <dir>` runs this script with the
# app's identity, window chrome, icon and Metro address as arguments. It is not
# part of boot.
#
# One app at a time per runner: with --replace, every rnqnx-host started
# from this directory is sent SIGTERM (never SIGKILL) before the new one
# starts. Without it the runner itself shows a running copy of the same app
# and exits.
#
# Environment: RNQNX_LOG (default /tmp/rnqnx-runner.log), RNQNX_PIDIN.
HERE=$(cd "$(dirname "$0")" && pwd)
BIN=$HERE/rnqnx-host
QT_ROOT=$HERE/qt
LOG=${RNQNX_LOG:-/tmp/rnqnx-runner.log}
PIDIN=${RNQNX_PIDIN:-pidin}
TERM_WAIT=${RNQNX_TERM_WAIT:-5}

# Pids of this user's rnqnx-host processes (every user's when run as root).
running_pids() {
  me=$(id -u)
  me_name=$(id -un 2>/dev/null)
  "$PIDIN" -F '%a %N %U' 2>/dev/null | while read -r pid name uid rest; do
    case $pid in '' | *[!0-9]*) continue ;; esac
    [ "$me" = 0 ] || [ "$uid" = "$me" ] || [ "$uid" = "$me_name" ] || continue
    [ "${name##*/}" = rnqnx-host ] || continue
    [ "$pid" = "$$" ] && continue
    echo "$pid"
  done
}

terminate_running() {
  pids=$(running_pids)
  [ -n "$pids" ] || return 0
  # shellcheck disable=SC2086
  kill $pids 2>/dev/null
  n=0
  while [ -n "$(running_pids)" ]; do
    n=$((n + 1))
    if [ "$n" -gt "$TERM_WAIT" ]; then
      echo "rnqnx: rnqnx-host (pid $(running_pids | tr '\n' ' ')) did not stop after SIGTERM; not starting a second copy" >&2
      return 1
    fi
    sleep 1
  done
  return 0
}

# The runner's own libraries and Qt first, then the board's graphics stack.
export LD_LIBRARY_PATH="$HERE/lib:$QT_ROOT/lib:/data/pi400-graphics-compat/lib/dll:/data/pi400-graphics-compat/usr/lib:/data/pi400-graphics-compat/usr/lib/graphics/rpi4-drm:/usr/lib"
export QT_QPA_PLATFORM=qnx:no-fullscreen
export QT_QPA_PLATFORM_PLUGIN_PATH=$QT_ROOT/plugins/platforms
export QT_PLUGIN_PATH=$QT_ROOT/plugins
export QML_IMPORT_PATH=$QT_ROOT/qml
export QML2_IMPORT_PATH=$QT_ROOT/qml
export QT_QPA_FONTDIR=/usr/share/fonts/dejavu
export QT_FORCE_STDERR_LOGGING=1
unset QT_QUICK_BACKEND
unset DL_DEBUG

replace=
for arg in "$@"; do
  [ "$arg" = --replace ] && replace=1
done

if [ -n "$replace" ]; then
  terminate_running || exit 1
fi

[ -t 1 ] || exec >>"$LOG" 2>&1
cd "$HERE" || exit 1
exec "$BIN" "$@"
