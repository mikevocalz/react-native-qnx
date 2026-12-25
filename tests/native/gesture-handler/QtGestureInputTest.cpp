// SPDX-License-Identifier: MIT
// Host test for the Qt half of Gesture Handler input: two touch points, sent
// through Qt's window-system input path (QTest::touchEvent, the same
// QWindowSystemInterface route a touch driver uses) to a QQuickWindow, must
// reach the recognizer registry as two pointers and drive a pinch and a
// rotation. Synthetic input on the offscreen platform; this is not evidence
// from a physical touch panel.
#include "QtGestureInput.h"

#include <QGuiApplication>
#include <QPointingDevice>
#include <QQuickWindow>
#include <QTest>

#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

using namespace rnqnx::gesture;

namespace {

int failures = 0;
#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  QQuickWindow window;
  window.resize(400, 400);

  window.show();
  if (!QTest::qWaitForWindowExposed(&window)) {
    std::fprintf(stderr, "window was not exposed\n");
    return 1;
  }
  QPointingDevice* device = QTest::createTouchDevice();

  Registry registry;
  std::vector<GestureEvent> log;
  registry.setSink([&log](const GestureEvent& e) { log.push_back(e); });
  registry.setHitTest([](int, double x, double y) {
    return ViewHit{x >= 0 && x < 400 && y >= 0 && y < 400, x, y};
  });
  registry.create("PinchGestureHandler", 1, {});
  registry.create("RotationGestureHandler", 2, {});
  registry.attach(1, 1, 1);
  registry.attach(2, 1, 1);
  registry.setRelations(1, {{2}, {}, {}});
  registry.setRelations(2, {{1}, {}, {}});

  // The filter is a child of the window and observes its events.
  new QtGestureInput(registry, window);

  QTest::touchEvent(&window, device).press(11, QPoint(150, 200)).press(42, QPoint(250, 200));
  CHECK(registry.stateOf(1) == State::Began);
  CHECK(registry.stateOf(2) == State::Began);
  // Spread to 200 px and turn a quarter clockwise around (200, 200).
  QTest::touchEvent(&window, device).move(11, QPoint(200, 100)).move(42, QPoint(200, 300));
  CHECK(registry.stateOf(1) == State::Active);
  CHECK(registry.stateOf(2) == State::Active);

  int maxPointers = 0;
  double scale = 0, rotation = 0;
  for (const auto& e : log) {
    maxPointers = std::max(maxPointers, e.data.numberOfPointers);
    if (e.handlerTag == 1) scale = e.data.scale;
    if (e.handlerTag == 2) rotation = e.data.rotation;
  }
  CHECK(maxPointers == 2);
  CHECK(std::abs(scale - 2.0) < 1e-9);
  CHECK(std::abs(rotation - 3.14159265358979323846 / 2) < 1e-9);

  QTest::touchEvent(&window, device).release(11, QPoint(200, 100)).release(42, QPoint(200, 300));
  int ends = 0;
  for (const auto& e : log) ends += e.state == State::End && e.kind == EventKind::StateChange;
  CHECK(ends == 2);
  CHECK(!registry.hasActivePointers());

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("RNQNX_GESTURE_QT_INPUT_OK pointers=%d scale=%.3f rotation=%.4f\n", maxPointers, scale, rotation);
  return 0;
}
