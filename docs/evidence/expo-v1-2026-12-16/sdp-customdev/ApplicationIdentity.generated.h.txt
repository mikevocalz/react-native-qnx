#pragma once
#include "react-native-qnx/runtime/ApplicationIdentity.h"
namespace rnqnx::runtime {
inline ApplicationIdentity configuredApplicationIdentity() {
  return {QString::fromUtf8("org.example.notes"), QString::fromUtf8("Field Notes"),
      QString::fromUtf8("main"), true};
}
// Edges of the staged icons/icon-<size>.png set, from native-app.json.
inline QList<int> configuredIconSizes() { return {16, 24, 32, 48, 64, 96, 128, 192, 256, 512}; }
}
