#include <QGuiApplication>
#include <QImageReader>
#include <QQuickWindow>
#include <cstdio>

#include "RiveItem.h"

// The 640 x 480 Fabric fixture has a 432px artboard and a moving blue ball.
// Check its area rather than its exact position or antialiased edge pixels.
static int verifyFabric(const QString& file) {
  QImageReader reader(file, "png");
  if (reader.size() != QSize(640, 480)) return 20;
  const QImage image = reader.read().convertToFormat(QImage::Format_ARGB32);
  if (image.isNull()) return 21;
  int blue = 0;
  for (int y = 24; y < 456; ++y) {
    const auto* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
    for (int x = 104; x < 536; ++x) {
      const auto p = row[x];
      if (qAlpha(p) > 240 && qBlue(p) > 230 && qRed(p) < 70 &&
          qGreen(p) > 60 && qGreen(p) < 110) ++blue;
    }
  }
  std::printf("Rive ball pixels: %d\n", blue);
  return blue >= 12000 && blue <= 16000 ? 0 : 22;
}

int main(int argc, char** argv) {
  if (argc >= 2 && QString::fromLocal8Bit(argv[1]) == "--verify-fabric")
    return argc == 3 ? verifyFabric(QString::fromLocal8Bit(argv[2])) : 23;
  QGuiApplication app(argc, argv);
  using rnqnx::views::RiveItem;
  QQuickWindow window;
  window.resize(480, 640);
  RiveItem item(window.contentItem());
  item.setSize({480, 640});
  int ready = 0, errors = 0;
  QObject::connect(&item, &RiveItem::ready, [&](QString name) {
    ++ready;
    std::printf("loaded %s\n", qPrintable(name));
  });
  QObject::connect(&item, &RiveItem::failed, [&](QString reason) {
    ++errors;
    std::fprintf(stderr, "%s\n", qPrintable(reason));
  });
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, false);
  const auto first = item.frame();
  if (ready != 1 || first.isNull() || errors) return 1;
  int changed = 0;
  for (int i = 0; i < 30; ++i) {
    item.advance(1.0f / 30);
    if (item.frame() != first) ++changed;
  }
  std::printf("changed frames: %d/30\n", changed);
  if (changed != 30) return 2;
  // Freeze the simulation before Qt processes timers during window creation.
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, true);
  window.show();
  app.processEvents();
  const auto capture = window.grabWindow();
  if (capture.size() != QSize(480, 640)) return 12;
  if (argc > 1 && !capture.save(QString::fromLocal8Bit(argv[1]))) return 13;
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, false);
  item.advance(0.2f);
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, true);
  app.processEvents();
  const auto next = window.grabWindow();
  if (next.size() != capture.size() || capture == next) return 14;
  std::printf("window %dx%d backend %d\n", capture.width(), capture.height(),
              int(window.rendererInterface()->graphicsApi()));
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, true);
  auto paused = item.frame();
  item.advance(0.1f);
  if (ready != 1 || paused != item.frame()) return 3;
  item.setSize({320, 240});
  if (item.frame().size() != QSize(320, 240)) return 4;
  item.configure("../ball_test.riv", {}, {}, {}, {}, false);
  if (!item.frame().isNull() || errors != 1) return 5;
  item.configure("ball_test.riv", "absent", {}, {}, {}, false);
  item.configure("ball_test.riv", {}, "missing", {}, {}, false);
  item.configure("ball_test.riv", {}, {}, {}, "{\"missing\":1}", false);
  if (errors != 4 || !item.frame().isNull()) return 6;
  item.configure("ball_test.riv", "Artboard", {}, {}, {}, false);
  if (ready != 2 || item.frame().isNull()) return 7;
  item.configure("rocket.riv", {}, {}, "Button",
                 R"({"Hover":true,"Press":false})", false);
  if (ready != 3 || errors != 4) return 8;
  item.configure("animation_reset_cases.riv", {}, {},
                 "blend-states-state-machine", R"({"blend-value":0})", false);
  item.advance(0.1f);
  auto before = item.frame();
  item.configure("animation_reset_cases.riv", {}, {},
                 "blend-states-state-machine", R"({"blend-value":12.5})",
                 false);
  item.advance(0.1f);
  if (ready != 4 || errors != 4 || before == item.frame()) return 9;
  item.configure("state_machine_triggers.riv", "main", {}, "State Machine 1",
                 {}, false);
  item.fire("Trigger 1", 1);
  item.fire("Trigger 1", 1);
  item.fire("Trigger 1", 2);
  if (ready != 5 || errors != 4) return 10;
  item.fire("unknown", 3);
  if (errors != 5) return 11;
  return 0;
}
