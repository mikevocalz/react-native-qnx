// SPDX-License-Identifier: MIT
// Gives librnqnx-embed a fake host table (a photo store and a camera) the way
// marathon-screen gives it the real one, mounts apps/rn-playground/
// embed-media-fixture.js, and checks what the app's Nitro objects did: from
// the squares the app draws (one per check, green when it passed) and from
// the calls the fake host received.
//
// Host evidence under QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software;
// it proves nothing about the R1 itself.

#include "react-native-qnx/embed/rnqnx_embed_host.h"
#include "react-native-qnx/embed/rnqnx_embed_loader.h"

#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  std::fflush(stdout);
  if (!ok) ++g_failures;
}

void wait(int ms) {
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}

const QColor kPass(0x00, 0xff, 0x00);
const QColor kRollImage(0xff, 0x00, 0xff);
const QColor kRed(0xff, 0x00, 0x00);
const QColor kBlue(0x00, 0x00, 0xff);
const QColor kPreviewColor(0x00, 0xff, 0xff);
constexpr QPoint kSlot(20, 20);

// Squares of the fixture's CHECKS, by index.
enum Check {
  kNitro,
  kLibraryList,
  kLibraryTrash,
  kLibraryErase,
  kLibraryCapability,
  kEditorOpen,
  kEditorPreview,
  kEditorExport,
  kInput,
  kR1Status,
  kCameraCapture,
  kCameraCaptureFailed,
  kCameraStop,
  kAlbums,
};

QPoint squareCentre(int index) {
  return kSlot + QPoint(4 + (index % 10) * 20 + 8, 4 + (index / 10) * 20 + 8);
}

QColor pixel(QQuickWindow& window, QPoint at) {
  const QImage frame = window.grabWindow();
  const qreal dpr = frame.devicePixelRatio();
  return frame.pixelColor(QPoint(qRound(at.x() * dpr), qRound(at.y() * dpr)));
}

bool waitForPixel(QQuickWindow& window, QPoint at, const QColor& expected, int timeoutMs = 5000) {
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < timeoutMs) {
    if (pixel(window, at) == expected) return true;
    wait(30);
  }
  return pixel(window, at) == expected;
}

/// Serves "image://roll/<id>", as the host's own provider does for photos.
class RollProvider final : public QQuickImageProvider {
 public:
  RollProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
  QImage requestImage(const QString&, QSize* size, const QSize&) override {
    QImage image(8, 8, QImage::Format_RGBA8888);
    image.fill(kRollImage);
    if (size != nullptr) *size = image.size();
    return image;
  }
};

/// The host side of rnqnx_embed_host.h: three photos, no favourites, a wheel,
/// and an R1 camera whose second shot times out.
struct FakeHost {
  rnqnx_embed_api* api{nullptr};
  std::vector<rnqnx_host_photo> photos;
  uint64_t nextId{4};
  std::vector<std::pair<uint64_t, uint32_t>> changes;
  rnqnx_host_camera camera{};
  std::vector<int> holds;
  int captures{0};
  int lastCaptureFront{-1};
  // The live viewfinder: sides camera_facing was given, previews shown and
  // handed back.
  std::vector<int> facings;
  int previews{0};
  int previewsReleased{0};
  // What photo_add was given.
  QImage added;
  uint32_t addedQuality{0};
  bool calledOffGuiThread{false};

  void noteThread() {
    if (QThread::currentThread() != QCoreApplication::instance()->thread()) calledOffGuiThread = true;
  }
  rnqnx_host_photo* find(uint64_t id) {
    const auto found = std::find_if(photos.begin(), photos.end(), [id](const auto& p) { return p.id == id; });
    return found == photos.end() ? nullptr : &*found;
  }
};

FakeHost& self(void* context) {
  auto& host = *static_cast<FakeHost*>(context);
  host.noteThread();
  return host;
}

uint32_t fakePhotos(void* context, rnqnx_host_photo* out, uint32_t capacity) {
  auto& host = self(context);
  // Newest first.
  const auto count = static_cast<uint32_t>(host.photos.size());
  for (uint32_t i = 0; i < count && i < capacity; ++i) out[i] = host.photos[count - 1 - i];
  return count;
}

int fakePhotoChange(void* context, uint64_t id, uint32_t operation) {
  auto& host = self(context);
  host.changes.emplace_back(id, operation);
  auto* photo = host.find(id);
  if (photo == nullptr) return RNQNX_HOST_MISSING;
  switch (operation) {
    case RNQNX_HOST_PHOTO_TRASH:
      photo->flags |= RNQNX_HOST_PHOTO_TRASHED;
      photo->trash_expires_ms = 5000;
      // A host may report the change before its own call returns.
      host.api->host_event(RNQNX_HOST_EVENT_PHOTOS, RNQNX_HOST_CHANGE_UPDATED, static_cast<int64_t>(id));
      return RNQNX_HOST_OK;
    case RNQNX_HOST_PHOTO_ERASE:
      host.photos.erase(host.photos.begin() + (photo - host.photos.data()));
      host.api->host_event(RNQNX_HOST_EVENT_PHOTOS, RNQNX_HOST_CHANGE_REMOVED, static_cast<int64_t>(id));
      return RNQNX_HOST_OK;
    default:
      return RNQNX_HOST_FAILED;
  }
}

int fakeCapacity(void* context, rnqnx_host_capacity* out) {
  self(context);
  *out = rnqnx_host_capacity{1000, 400, 600, 4};
  return RNQNX_HOST_OK;
}

int fakePhotoUrl(void* context, uint64_t id, int thumbnail, char* url, size_t length) {
  self(context);
  std::snprintf(url, length, "image://roll/%llu%s", static_cast<unsigned long long>(id),
                thumbnail != 0 ? "?thumb" : "");
  return RNQNX_HOST_OK;
}

int fakePhotoPixels(void* context, uint64_t id, uint32_t, rnqnx_host_pixels sink, void* to) {
  auto& host = self(context);
  if (host.find(id) == nullptr) return RNQNX_HOST_MISSING;
  // 4x2, red on the left and blue on the right, in rows wider than the pixels.
  constexpr uint32_t kStride = 20;
  uint8_t rows[2 * kStride] = {};
  for (int y = 0; y < 2; ++y) {
    for (int x = 0; x < 4; ++x) {
      uint8_t* p = rows + y * kStride + x * 4;
      p[0] = x < 2 ? 255 : 0;
      p[2] = x < 2 ? 0 : 255;
      p[3] = 255;
    }
  }
  sink(to, rows, 4, 2, kStride);
  return RNQNX_HOST_OK;
}

int fakePhotoAdd(void* context, const uint8_t* rgba, uint32_t width, uint32_t height, uint32_t stride,
                 uint32_t quality, uint64_t* id) {
  auto& host = self(context);
  host.added = QImage(rgba, static_cast<int>(width), static_cast<int>(height), static_cast<int>(stride),
                      QImage::Format_RGBA8888)
                   .copy();
  host.addedQuality = quality;
  *id = host.nextId++;
  host.photos.push_back(rnqnx_host_photo{*id, 9000, 0, width, height, 64, 0});
  return RNQNX_HOST_OK;
}

int fakeCamera(void* context, rnqnx_host_camera* out) {
  *out = self(context).camera;
  return RNQNX_HOST_OK;
}

int fakeCameraHold(void* context, int open) {
  self(context).holds.push_back(open);
  return RNQNX_HOST_OK;
}

int fakeCameraCapture(void* context, int front, uint64_t token) {
  auto& host = self(context);
  host.lastCaptureFront = front;
  const bool store = ++host.captures == 1;
  // The result arrives later, as it does from the real camera.
  QTimer::singleShot(20, QCoreApplication::instance(), [&host, token, store] {
    int64_t result = -static_cast<int64_t>(RNQNX_HOST_CAPTURE_TIMEOUT);
    if (store) {
      const uint64_t id = host.nextId++;
      host.photos.push_back(rnqnx_host_photo{id, 12000, 0, 360, 480, 2048, 0});
      result = static_cast<int64_t>(id);
    }
    host.api->host_event(RNQNX_HOST_EVENT_CAPTURED, static_cast<int64_t>(token), result);
  });
  return RNQNX_HOST_OK;
}

/// A stand-in for the host's live picture: cyan, filling the preview view.
class FakePicture final : public QQuickItem {
 public:
  explicit FakePicture(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
    setSize(parent->size());
    QObject::connect(parent, &QQuickItem::widthChanged, this, [this, parent] { setSize(parent->size()); });
    QObject::connect(parent, &QQuickItem::heightChanged, this, [this, parent] { setSize(parent->size()); });
  }

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override {
    auto* node = old != nullptr ? static_cast<QSGSimpleRectNode*>(old) : new QSGSimpleRectNode;
    node->setRect(boundingRect());
    node->setColor(kPreviewColor);
    return node;
  }
};

void* fakeCameraPreview(void* context, void* parent) {
  ++self(context).previews;
  return new FakePicture(static_cast<QQuickItem*>(parent));
}

void fakeCameraPreviewRelease(void* context, void* preview) {
  ++self(context).previewsReleased;
  delete static_cast<FakePicture*>(preview);
}

int fakeCameraFacing(void* context, int front) {
  self(context).facings.push_back(front);
  return RNQNX_HOST_OK;
}

constexpr const char* kSceneQml = R"(
import QtQuick
Rectangle {
  width: 240; height: 190
  color: "#000000"
  Item { objectName: "slot"; x: 20; y: 20; width: 200; height: 150 }
}
)";

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  char error[512] = {0};
  rnqnx_embed_api api{};
  if (rnqnx_embed_load(RNQNX_EMBED_LIBRARY, &api, error, sizeof error) != 0) {
    std::printf("FAIL loading %s: %s\n", RNQNX_EMBED_LIBRARY, error);
    return 1;
  }
  check(api.set_host != nullptr && api.host_event != nullptr && api.input != nullptr,
        "the library exports rnqnx_embed_set_host, rnqnx_embed_host_event and rnqnx_embed_input");
  if (api.set_host == nullptr || api.host_event == nullptr || api.input == nullptr) return 1;

  FakeHost fake;
  fake.api = &api;
  fake.photos = {
      rnqnx_host_photo{1, 1000, 0, 4, 2, 100, RNQNX_HOST_PHOTO_SCREENSHOT},
      rnqnx_host_photo{2, 2000, 0, 4, 2, 100, 0},
      rnqnx_host_photo{3, 3000, 0, 4, 2, 100, 0},
  };
  fake.camera.state = RNQNX_HOST_CAMERA_READY;
  fake.camera.facing = RNQNX_HOST_FACING_PARKED;
  fake.camera.generation = 7;
  fake.camera.board_milli_celsius = 31000;
  fake.camera.has_front = 1;
  fake.camera.has_back = 1;
  fake.camera.photo_width = 360;
  fake.camera.photo_height = 480;

  rnqnx_embed_host table{};
  table.struct_size = sizeof(table);
  table.context = &fake;
  table.photos = fakePhotos;
  table.photo_change = fakePhotoChange;
  table.capacity = fakeCapacity;
  table.photo_url = fakePhotoUrl;
  table.photo_pixels = fakePhotoPixels;
  table.photo_add = fakePhotoAdd;
  table.camera = fakeCamera;
  table.camera_hold = fakeCameraHold;
  table.camera_capture = fakeCameraCapture;
  table.camera_preview = fakeCameraPreview;
  table.camera_preview_release = fakeCameraPreviewRelease;
  table.camera_facing = fakeCameraFacing;
  table.features = RNQNX_HOST_FEATURE_WHEEL | RNQNX_HOST_FEATURE_TRASH | RNQNX_HOST_FEATURE_R1;

  rnqnx_embed_host tooSmall{};
  tooSmall.struct_size = sizeof(uint32_t);
  check(api.set_host(&tooSmall) == -1, "a host table too small to hold its context is refused");
  check(api.set_host(&table) == 0, "the host table is accepted");

  QQuickWindow window;
  QQmlEngine engine;
  engine.addImageProvider(QStringLiteral("roll"), new RollProvider);
  QQmlComponent component(&engine);
  component.setData(QByteArray(kSceneQml), QUrl());
  std::unique_ptr<QQuickItem> scene(qobject_cast<QQuickItem*>(component.create()));
  if (!scene) {
    std::printf("FAIL host scene: %s\n", qPrintable(component.errorString()));
    return 1;
  }
  scene->setParentItem(window.contentItem());
  window.resize(240, 190);
  window.show();
  auto* slot = scene->findChild<QQuickItem*>(QStringLiteral("slot"));
  wait(50);

  {
    rnqnx_embed_root* root =
        api.create(slot, RNQNX_EMBED_MEDIA_FIXTURE_BUNDLE, "EmbedMediaFixture", nullptr, error, sizeof error);
    check(root != nullptr, "the media fixture mounts");
    if (root == nullptr) {
      std::printf("  create said: %s\n", error);
      return 1;
    }
    const auto passed = [&](Check index) { return waitForPixel(window, squareCentre(index), kPass); };

    check(passed(kNitro), "NitroModulesProxy exists and all five classes construct");

    check(passed(kLibraryList), "MediaLibrary lists the host's photos with the host's URLs");
    check(waitForPixel(window, kSlot + QPoint(24, 120), kRollImage),
          "an <Image> shows a photo through the host's image:// URL");
    check(passed(kLibraryTrash), "trash reaches the host and the change listener hears it");
    check(passed(kLibraryErase), "deletePermanently reaches the host and the change listener hears it");
    check(passed(kLibraryCapability),
          "capacity is the host's, canFavorite is false without the favourites bit, and a change the host "
          "cannot make rejects with its code");
    const std::vector<std::pair<uint64_t, uint32_t>> expectedChanges = {
        {2, RNQNX_HOST_PHOTO_TRASH}, {3, RNQNX_HOST_PHOTO_ERASE}, {77, RNQNX_HOST_PHOTO_TRASH}};
    check(passed(kAlbums),
          "getAlbums lists All photos, Camera roll and Screenshots from the store's marks, and an album "
          "query lists only its photos");
    check(fake.changes == expectedChanges, "the host saw exactly the trash and erase calls, and no favourite call");

    check(passed(kEditorOpen), "PhotoEditor opens a session on the host's pixels");
    check(passed(kEditorPreview), "renderPreview returns the edited pixels");
    check(waitForPixel(window, kSlot + QPoint(80, 120), kRed), "an <Image> shows renderPreviewToFile's URL");
    check(passed(kEditorExport), "exportCopy resolves with the photo the host stored");
    check(fake.added.width() == 2 && fake.added.height() == 4 && fake.addedQuality == 90 &&
              fake.added.pixelColor(0, 0) == kRed && fake.added.pixelColor(1, 1) == kRed &&
              fake.added.pixelColor(0, 2) == kBlue && fake.added.pixelColor(1, 3) == kBlue,
          "photo_add was given the photo turned a quarter clockwise, at quality 90");

    check(passed(kCameraCapture), "capturePhotoToFile resolves with the photo the host stored");
    check(passed(kCameraCaptureFailed), "a capture the host times out rejects with r1/timeout");
    check(passed(kCameraStop), "stop releases the camera and later captures reject");
    check(fake.holds == std::vector<int>({1, 0}) && fake.captures == 2 && fake.lastCaptureFront == 0,
          "the host camera was held once, shot twice facing away, and released");
    check(fake.facings == std::vector<int>({0}), "configure told the host the session faces away");
    check(fake.previews == 1 && waitForPixel(window, kSlot + QPoint(140, 120), kPreviewColor),
          "the MarathonCameraPreview view shows the host's live picture");

    // Hardware input reaches listeners only, and says whether one took it.
    check(api.input(root, RNQNX_INPUT_WHEEL, 3) == 0, "the wheel is unhandled while nothing listens for it");
    check(api.input(root, RNQNX_INPUT_ACTION, 0) == 1, "a command is handled by the command listener");
    check(api.input(root, RNQNX_INPUT_WHEEL, 3) == 1, "the wheel is handled once a listener was added");
    check(passed(kInput), "MediaInput delivered the command and the wheel steps");
    check(api.input(nullptr, RNQNX_INPUT_WHEEL, 1) == -1, "input on a NULL root is refused");

    // The camera heats up; the host says so.
    fake.camera.state = RNQNX_HOST_CAMERA_TOO_HOT;
    fake.camera.board_milli_celsius = 71000;
    fake.camera.last_failure = RNQNX_HOST_CAPTURE_TIMEOUT;
    api.host_event(RNQNX_HOST_EVENT_CAMERA, 0, 0);
    check(passed(kR1Status), "R1CameraStatus reports the snapshot and the change");

    check(!fake.calledOffGuiThread, "every host call ran on the GUI thread");
    api.destroy(root);
    check(fake.previewsReleased == 1, "unmounting the app handed the live picture back to the host");
  }

  // An event with no app mounted has nobody to tell and must not crash.
  api.host_event(RNQNX_HOST_EVENT_PHOTOS, RNQNX_HOST_CHANGE_RESET, 0);
  check(api.set_host(nullptr) == 0, "the host table can be taken away");

  rnqnx_embed_unload(&api);
  std::printf("%s: %d failure(s)\n",
              g_failures == 0 ? "RNQNX_EMBED_MEDIA_HOST_TEST_PASSED" : "RNQNX_EMBED_MEDIA_HOST_TEST_FAILED",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
