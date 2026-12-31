// Embeds a React Native root in part of someone else's Qt Quick scene, the way
// marathon-screen on the R1 will: the library is dlopen()ed and reached only
// through the C entry point in rnqnx_embed.h.
//
// The host scene is a green window with its own MouseArea, a 200x150 slot the
// app is mounted into, and a blue host overlay drawn above part of the slot.
// The fixture app (apps/rn-playground/embed-fixture.js) fills its root red,
// turns it yellow on every other press, draws a magenta square outside its own
// rectangle and a black square in its bottom-right corner.
//
// Host evidence under QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software;
// it proves nothing about the R1 itself.

#include "react-native-qnx/embed/rnqnx_embed_loader.h"

#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define RNQNX_EMBED_TEST_ASAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define RNQNX_EMBED_TEST_ASAN 1
#endif
#if defined(RNQNX_EMBED_TEST_ASAN)
#include <sanitizer/allocator_interface.h>
#endif

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  std::fflush(stdout);
  if (!ok) ++g_failures;
}

constexpr const char* kSceneQml = R"(
import QtQuick
Rectangle {
  id: scene
  width: 400; height: 300
  color: "#00ff00"
  property int hostTaps: 0
  property int overlayTaps: 0
  MouseArea { anchors.fill: parent; onPressed: scene.hostTaps++ }
  Item { objectName: "slot"; x: 100; y: 60; width: 200; height: 150 }
  Rectangle {
    x: 120; y: 170; width: 60; height: 60
    color: "#0000ff"
    MouseArea { anchors.fill: parent; onPressed: scene.overlayTaps++ }
  }
}
)";

const QColor kHostGreen(0x00, 0xff, 0x00);
const QColor kAppRed(0xff, 0x00, 0x00);
const QColor kAppYellow(0xff, 0xff, 0x00);
const QColor kBlack(0x00, 0x00, 0x00);

// Points in window coordinates.
const QPoint kInsideApp(250, 130);       // In the slot, clear of text and squares.
const QPoint kOverflow(60, 20);          // On the app's magenta square, outside the slot.
const QPoint kOutsideSlot(350, 30);      // Plain host background.
const QPoint kOnOverlay(150, 190);       // Host overlay drawn above the slot.
const QPoint kCorner(290, 200);          // The app's black square at 200x150.
const QPoint kCornerResized(350, 230);   // The black square after resizing to 260x180.

void wait(int ms) {
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}

QColor pixel(QQuickWindow& window, QPoint at) {
  const QImage frame = window.grabWindow();
  const qreal dpr = frame.devicePixelRatio();
  return frame.pixelColor(QPoint(qRound(at.x() * dpr), qRound(at.y() * dpr)));
}

bool waitForPixel(QQuickWindow& window, QPoint at, const QColor& expected, int timeoutMs = 3000) {
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < timeoutMs) {
    if (pixel(window, at) == expected) return true;
    wait(30);
  }
  return pixel(window, at) == expected;
}

void tap(QQuickWindow& window, QPoint at) {
  const QPointF point(at);
  const QPointF global = window.mapToGlobal(point);
  QMouseEvent press(QEvent::MouseButtonPress, point, point, global, Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier, QPointingDevice::primaryPointingDevice());
  QCoreApplication::sendEvent(&window, &press);
  QMouseEvent release(QEvent::MouseButtonRelease, point, point, global, Qt::LeftButton,
                      Qt::NoButton, Qt::NoModifier, QPointingDevice::primaryPointingDevice());
  QCoreApplication::sendEvent(&window, &release);
}

struct Mounted {
  rnqnx_embed_api& api;
  rnqnx_embed_root* root{nullptr};
  ~Mounted() {
    if (root != nullptr) api.destroy(root);
  }
};

rnqnx_embed_root* mount(rnqnx_embed_api& api, QQuickItem& slot, const char* bundle,
                        char* error, size_t errorLength) {
  return api.create(&slot, bundle, "EmbedFixture", R"({"label":"embedded"})", error, errorLength);
}

std::size_t heapBytes() {
#if defined(RNQNX_EMBED_TEST_ASAN)
  return __sanitizer_get_current_allocated_bytes();
#else
  return 0;
#endif
}

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  char error[512] = {0};

  // A store built for another ABI is refused before create is ever called.
  {
    rnqnx_embed_api wrong{};
    const int loaded = rnqnx_embed_load(RNQNX_EMBED_WRONG_ABI_LIBRARY, &wrong, error, sizeof error);
    check(loaded != 0 && std::strstr(error, "ABI version mismatch") != nullptr &&
              wrong.create == nullptr,
          "a library reporting another ABI version is refused");
    std::printf("  loader said: %s\n", error);
  }

  rnqnx_embed_api api{};
  if (rnqnx_embed_load(RNQNX_EMBED_LIBRARY, &api, error, sizeof error) != 0) {
    std::printf("FAIL loading %s: %s\n", RNQNX_EMBED_LIBRARY, error);
    return 1;
  }
  check(api.abi_version() == RNQNX_EMBED_ABI_VERSION, "the library reports this header's ABI version");

  QQuickWindow window;
  QQmlEngine engine;
  QQmlComponent component(&engine);
  component.setData(QByteArray(kSceneQml), QUrl());
  std::unique_ptr<QQuickItem> scene(qobject_cast<QQuickItem*>(component.create()));
  if (!scene) {
    std::printf("FAIL host scene: %s\n", qPrintable(component.errorString()));
    return 1;
  }
  scene->setParentItem(window.contentItem());
  window.resize(400, 300);
  window.show();
  auto* slot = scene->findChild<QQuickItem*>(QStringLiteral("slot"));
  check(slot != nullptr, "the host scene has a slot item");
  if (slot == nullptr) return 1;
  wait(50);

  {
    error[0] = '\0';
    rnqnx_embed_root* missing =
        api.create(slot, "/nonexistent/app.hbc", "EmbedFixture", nullptr, error, sizeof error);
    check(missing == nullptr && std::strncmp(error, "3:", 2) == 0,
          "a missing bundle fails with code 3 and no root");
    std::printf("  create said: %s\n", error);
    error[0] = '\0';
    rnqnx_embed_root* badProps =
        api.create(slot, RNQNX_EMBED_FIXTURE_BUNDLE, "EmbedFixture", "[1]", error, sizeof error);
    check(badProps == nullptr && std::strncmp(error, "6:", 2) == 0,
          "initial props that are not a JSON object fail with code 6");
  }

  {
    Mounted mounted{api};
    error[0] = '\0';
    mounted.root = mount(api, *slot, RNQNX_EMBED_FIXTURE_BUNDLE, error, sizeof error);
    check(mounted.root != nullptr, "the fixture app mounts into the slot");
    if (mounted.root == nullptr) {
      std::printf("  create said: %s\n", error);
      return 1;
    }

    // The library serves data: URIs under its own image provider id, so a
    // host that links its own copy of React Native keeps "rnqnx".
    check(engine.imageProvider(QStringLiteral("rnqnx-embed")) != nullptr,
          "the library registers its image provider as rnqnx-embed");
    check(engine.imageProvider(QStringLiteral("rnqnx")) == nullptr,
          "the library leaves the rnqnx image provider id to the host");

    // Rendering stays inside the slot.
    check(waitForPixel(window, kInsideApp, kAppRed), "the app draws inside the slot");
    check(pixel(window, kCorner) == kBlack, "the app is laid out at the slot's size");
    check(pixel(window, kOverflow) == kHostGreen,
          "a child positioned outside the root is not drawn outside the slot");
    check(pixel(window, kOutsideSlot) == kHostGreen, "the host scene outside the slot is untouched");
    check(pixel(window, QPoint(99, 100)) == kHostGreen && pixel(window, QPoint(101, 100)) == kAppRed,
          "the app's left edge is the slot's left edge");
    check(pixel(window, kOnOverlay) == QColor(0, 0, 0xff), "the host overlay stays above the app");

    const auto hostTaps = [&] { return scene->property("hostTaps").toInt(); };
    const auto overlayTaps = [&] { return scene->property("overlayTaps").toInt(); };

    // A press inside reaches JavaScript and not the host item underneath.
    tap(window, kInsideApp);
    check(waitForPixel(window, kInsideApp, kAppYellow), "a press inside the slot reaches JavaScript");
    check(hostTaps() == 0, "a press inside the slot does not reach the host item beneath it");

    // Presses outside the slot, or on host items above it, do not.
    tap(window, kOverflow);
    wait(300);
    check(pixel(window, kInsideApp) == kAppYellow,
          "a press on a child drawn outside the root does not reach JavaScript");
    tap(window, kOutsideSlot);
    wait(300);
    check(pixel(window, kInsideApp) == kAppYellow, "a press outside the slot does not reach JavaScript");
    check(hostTaps() == 2, "presses outside the slot reach the host scene");
    tap(window, kOnOverlay);
    wait(300);
    check(pixel(window, kInsideApp) == kAppYellow,
          "a press on a host item above the slot does not reach JavaScript");
    check(overlayTaps() == 1, "a press on a host item above the slot reaches that item");

    // Back goes to the app's BackHandler listeners, and the host learns
    // whether one took it.
    check(api.hardware_back != nullptr && api.hardware_back(mounted.root) == 1,
          "Back is handled while the app has something to go back from");
    check(waitForPixel(window, kInsideApp, kAppRed), "the handled Back changed the app");
    check(api.hardware_back(mounted.root) == 0, "Back at the app's root is reported unhandled");
    check(api.hardware_back(nullptr) == -1, "Back on a NULL root is refused");
    tap(window, kInsideApp);
    check(waitForPixel(window, kInsideApp, kAppYellow), "a press still reaches JavaScript after Back");

    // Resizing the slot lays the app out again.
    slot->setSize(QSizeF(260, 180));
    check(waitForPixel(window, kCornerResized, kBlack), "resizing the slot relayouts the app");
    check(pixel(window, kCorner) == kAppYellow, "the old corner is plain app background after resizing");
    slot->setSize(QSizeF(200, 150));
    check(waitForPixel(window, kCorner, kBlack), "shrinking the slot relayouts the app");
  }
  check(slot->childItems().isEmpty(), "destroying the root leaves the slot empty");
  check(waitForPixel(window, kInsideApp, kHostGreen), "destroying the root clears its pixels");

  // Unmount and remount leave nothing behind. The first cycle warms Qt's
  // caches (font database, QML type compilation); growth is measured over the
  // cycles after it.
  constexpr int kCycles = 6;
  [[maybe_unused]] std::size_t baseline = 0;
  bool everyCycleMounted = true;
  for (int cycle = 0; cycle < kCycles; ++cycle) {
    {
      Mounted mounted{api};
      mounted.root = mount(api, *slot, RNQNX_EMBED_FIXTURE_BUNDLE, error, sizeof error);
      everyCycleMounted = everyCycleMounted && mounted.root != nullptr &&
                          waitForPixel(window, kInsideApp, kAppRed);
    }
    everyCycleMounted = everyCycleMounted && slot->childItems().isEmpty();
    wait(50);
    if (cycle == 0) baseline = heapBytes();
  }
  check(everyCycleMounted, "six mount and unmount cycles each render and leave the slot empty");
#if defined(RNQNX_EMBED_TEST_ASAN)
  const std::size_t after = heapBytes();
  const long long growth = static_cast<long long>(after) - static_cast<long long>(baseline);
  std::printf("  heap after warm-up %zu, after %d more cycles %zu (growth %lld bytes)\n", baseline,
              kCycles - 1, after, growth);
  // Measured on a macOS host: about 8 KB per cycle remains, from the system's
  // preferences cache that QSettings reads. Compiling the QML view types again
  // for every mount used to add about 80 KB per cycle; this bound catches that.
  constexpr long long kMaxGrowth = 200 * 1024;
  check(growth < kMaxGrowth, "remounting does not grow the heap");
#endif

  rnqnx_embed_unload(&api);
  std::printf("%s: %d failure(s)\n", g_failures == 0 ? "RNQNX_EMBED_HOST_TEST_PASSED" : "RNQNX_EMBED_HOST_TEST_FAILED",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
