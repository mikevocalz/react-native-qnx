#pragma once
// Generated from the consumer's native-app.json `window` object. Do not edit.
#include "WindowChromeModel.h"
namespace rnqnx::window {
inline WindowChromeConfig configuredWindowChrome() {
  WindowChromeConfig config;
  config.controls = parseControlsLayout(QStringLiteral("windows"));
  config.titleBarStyle = parseTitleBarStyle(QStringLiteral("default"));
  config.unavailableControls = parseUnavailableControls(QStringLiteral("hide"));
  constexpr int width = 1024;
  constexpr int height = 640;
  if (width > 0 && height > 0) config.initialSize = QSize(width, height);
  return config;
}
}  // namespace rnqnx::window
