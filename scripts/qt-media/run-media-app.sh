#!/bin/sh
# run-media-app.sh [app-dir] [app args...]
# The generated launcher owns the app id, Qt core paths and instance guard.
set -eu
A=${1:-/data/home/qnxuser/rnqnx-media-app}
[ $# -gt 0 ] && shift
export RNQNX_MEDIA_ROOT=${RNQNX_MEDIA_ROOT:-/data/home/qnxuser/qt612-media}
export RNQNX_APP_DIR="$A"
if ! grep -q RNQNX_MEDIA_ROOT "$A/run-app.sh"; then
  echo "rnqnx: regenerate the guarded run-app.sh with media support" >&2
  exit 1
fi
exec "$A/run-app.sh" "$@"
