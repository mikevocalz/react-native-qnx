#!/usr/bin/env bash
# Fails when librnqnx-embed would need a Qt module the R1 image does not ship.
#
#   scripts/ci/check-embed-qt-modules.sh path/to/librnqnx-embed.so
#
# Two checks: the library's Qt DT_NEEDED entries, and the QML imports in the
# Qt Quick sources compiled into it (a missing QML module fails at run time,
# not at load time, so DT_NEEDED alone would miss it).
set -euo pipefail

library="${1:?usage: $0 path/to/librnqnx-embed.so}"
# Qt 6.12.0 on the R1 image.
allowed_libs="Core Gui Network OpenGL Qml QmlMeta QmlModels QmlWorkerScript Quick Svg"
allowed_imports="QtQuick QtQml QtQuick.Window QtQml.Models QtQml.WorkerScript"

status=0
needed="$(readelf -d "$library" | sed -n 's/.*(NEEDED).*\[\(libQt6[^]]*\)\].*/\1/p')"
if [ -z "$needed" ]; then
  echo "no libQt6 DT_NEEDED entries found in $library" >&2
  exit 1
fi
echo "Qt DT_NEEDED entries of $library:"
for lib in $needed; do
  module="${lib#libQt6}"
  module="${module%%.so*}"
  if [[ " $allowed_libs " == *" $module "* ]]; then
    echo "  ok   $lib"
  else
    echo "  FAIL $lib (Qt$module is not on the R1 image)"
    status=1
  fi
done

echo "QML imports compiled into $library:"
imports="$(strings -n 8 "$library" | sed -n 's/^import \(Qt[A-Za-z0-9.]*\).*/\1/p' | sort -u)"
for import in $imports; do
  if [[ " $allowed_imports " == *" $import "* ]]; then
    echo "  ok   $import"
  else
    echo "  FAIL $import (its QML module is not on the R1 image)"
    status=1
  fi
done
exit "$status"
