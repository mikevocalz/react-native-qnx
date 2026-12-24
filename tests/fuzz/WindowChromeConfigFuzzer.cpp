// SPDX-License-Identifier: MIT
// libFuzzer target: the window chrome configuration and QPA spec parsing
// (native/window-chrome/WindowChromeModel.cpp). The `window` object comes
// from the app's native-app.json and the spec from QT_QPA_PLATFORM or argv;
// both are read before the first frame.
//
// The input is tried two ways: as the JSON `window` object, and as a
// QT_QPA_PLATFORM value / argv line.

#include "FuzzSupport.h"

#include "WindowChromeModel.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QStringList>

#include <stdexcept>
#include <string>
#include <vector>

using namespace rnqnx::window;

namespace {

void checkConfig(const QByteArray& bytes) {
  QJsonParseError error;
  const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
  if (error.error != QJsonParseError::NoError || !document.isObject()) return;
  WindowChromeConfig config;
  try {
    config = parseWindowChromeConfig(document.object());
  } catch (const std::invalid_argument&) {
    return;  // A rejected config is a documented outcome.
  }
  if (config.initialSize) {
    RNQNX_FUZZ_ASSERT(config.initialSize->width() >= 1 && config.initialSize->width() <= kMaxWindowEdge);
    RNQNX_FUZZ_ASSERT(config.initialSize->height() >= 1 && config.initialSize->height() <= kMaxWindowEdge);
  }
  const qreal width = config.initialSize ? config.initialSize->width() : 1280;
  for (const char* platform : {"qnx", "xcb", "wayland", "offscreen", "eglfs"}) {
    for (const auto surface : {SurfaceResize::Fixed, SurfaceResize::FollowsWindow}) {
      auto capabilities = capabilitiesForPlatform(QString::fromLatin1(platform), {}, surface);
      for (const auto& caps : {capabilities, withSizeKeepingWindowManager(capabilities)}) {
        const ChromeLayout layout = layoutChrome(config, caps, width);
        if (config.titleBarStyle == TitleBarStyle::None) {
          RNQNX_FUZZ_ASSERT(layout.controls.empty() && !layout.barVisible);
          continue;
        }
        // Every action is drawn, drawn disabled, or hidden; none twice or lost.
        RNQNX_FUZZ_ASSERT(layout.controls.size() + layout.hidden.size() == 3);
        RNQNX_FUZZ_ASSERT(layout.disabled.size() <= layout.controls.size());
      }
    }
  }
}

void checkPlatformSpec(const QByteArray& bytes) {
  const QString spec = QString::fromUtf8(bytes);
  for (const bool defaultIsQnx : {false, true}) {
    const QString windowed = windowedPlatformSpec(spec, defaultIsQnx);
    // Idempotent: run once per launch, but a relaunch passes its own output back.
    RNQNX_FUZZ_ASSERT(windowedPlatformSpec(windowed, defaultIsQnx) == windowed);
    // Every qnx entry ends up with no-fullscreen (WindowChromeModel.h).
    for (const QString& entry : windowed.split(QLatin1Char(';'))) {
      const QStringList parts = entry.split(QLatin1Char(':'));
      if (parts.first().trimmed() == QLatin1String("qnx")) {
        RNQNX_FUZZ_ASSERT(parts.contains(QStringLiteral("no-fullscreen")));
      }
    }
  }

  // The same text as an argv line: whitespace-separated words after argv[0].
  std::vector<std::string> words{"rnqnx"};
  for (const QByteArray& word : bytes.split(' ')) words.emplace_back(word.constData(), word.size());
  std::vector<const char*> argv;
  for (const auto& word : words) argv.push_back(word.c_str());
  const QStringList specs =
      platformSpecsFromArguments(static_cast<int>(argv.size()), argv.data(), spec);
  for (const char* platform : {"qnx", "wayland", "xcb"}) {
    const QStringList options = platformOptionsFor(QString::fromLatin1(platform), specs);
    (void)platformForcesFullScreen(QString::fromLatin1(platform), options);
  }
}

}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  rnqnx::fuzz::silenceQtMessages();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const QByteArray bytes = rnqnx::fuzz::bytesOf(data, size);
  checkConfig(bytes);
  checkPlatformSpec(bytes);
  return 0;
}
