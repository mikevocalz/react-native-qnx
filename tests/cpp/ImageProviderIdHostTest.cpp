// SPDX-License-Identifier: MIT
/*
 * The image provider id a standalone build uses.
 *
 * Qt Quick cannot read a data: URI, so this platform decodes it and serves the
 * pixels back as image://rnqnx/<key>. librnqnx-embed is the one exception: its
 * host may already hold a provider under "rnqnx", so the library registers as
 * "rnqnx-embed". Building the library must not change the id of the other
 * binaries in the same build tree; qt_react_host_host_test and the standalone
 * runner still serve image://rnqnx/ when RNQNX_BUILD_EMBED is ON.
 *
 * Host evidence only (offscreen platform). It does not prove a QNX or R1 run.
 */

#include "react-native-qnx/views/QnxImageProvider.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QGuiApplication>
#include <QLatin1String>
#include <QQmlEngine>
#include <QString>

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

// One transparent pixel, as React Native passes an inline image.
constexpr const char* kDataUri =
    "data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGMwTpv5HwAENAIyWy0K4AAAAABJRU5ErkJggg==";

int failures = 0;

void check(bool condition, const std::string& what) {
  if (!condition) {
    ++failures;
    std::cerr << "[FAIL] " << what << '\n';
  }
}

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  QQmlEngine engine;
  rnqnx::views::QtQuickItemFactory factory(engine);

  const QString id = QLatin1String(rnqnx::views::QnxImageProvider::providerId());
  check(id == QLatin1String("rnqnx"),
        "standalone provider id is \"rnqnx\", got \"" + id.toStdString() + "\"");
  check(engine.imageProvider(QStringLiteral("rnqnx")) != nullptr,
        "the factory registered its provider under \"rnqnx\"");

  const QString source = factory.resolveImageSource(QString::fromLatin1(kDataUri));
  check(source.startsWith(QStringLiteral("image://rnqnx/")),
        "a data URI resolves to image://rnqnx/, got " + source.toStdString());

  if (failures != 0) {
    std::cerr << failures << " image provider id check(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "RNQNX_IMAGE_PROVIDER_ID_OK rnqnx\n";
  return EXIT_SUCCESS;
}
