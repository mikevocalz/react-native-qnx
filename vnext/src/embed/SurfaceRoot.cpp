#include "react-native-qnx/embed/SurfaceRoot.h"

#include "react-native-qnx/embed/CoreViewTypes.h"
#include "react-native-qnx/runtime/QtReactHost.h"

#include <QQuickItem>
#include <QWindow>

namespace rnqnx::embed {
namespace {
bool isContentItem(const QQuickItem& item) {
  const auto* window = item.window();
  return window != nullptr && window->contentItem() == &item;
}

QSizeF surfaceSizeOf(const QQuickItem& root) {
  if (isContentItem(root)) return QSizeF(root.window()->size());
  return root.size();
}

float devicePixelRatioOf(const QQuickItem& root) {
  const auto* window = root.window();
  return window != nullptr ? static_cast<float>(window->devicePixelRatio()) : 1.0F;
}
}  // namespace

SurfaceRoot::SurfaceRoot(views::QtQuickItemFactory& factory, QQuickItem& rootItem,
                         facebook::react::SurfaceId surfaceId)
    : surfaceId_(surfaceId), layer_(factory, rootItem, surfaceId), adapter_(layer_),
      touch_(layer_, rootItem) {
  mapCoreComponents(adapter_);
  adapter_.setTouchDispatcher(&touch_);
  // Pointer input reaches React through the window, which sees every event
  // before an item does. A root that moves to another window takes the filter
  // with it.
  attachWindow(rootItem.window());
  windowChanged_ = QObject::connect(&rootItem, &QQuickItem::windowChanged, &touch_,
                                    [this](QQuickWindow* window) { attachWindow(window); });
}

SurfaceRoot::~SurfaceRoot() {
  QObject::disconnect(windowChanged_);
  attachWindow(nullptr);
  adapter_.setTouchDispatcher(nullptr);
}

void SurfaceRoot::attachWindow(QQuickWindow* window) {
  if (filteredWindow_ == window) return;
  if (filteredWindow_) filteredWindow_->removeEventFilter(&touch_);
  filteredWindow_ = window;
  if (window != nullptr) window->installEventFilter(&touch_);
}

QSizeF SurfaceRoot::size() const {
  return surfaceSizeOf(rootItem());
}

float SurfaceRoot::devicePixelRatio() const {
  return devicePixelRatioOf(rootItem());
}

SurfaceSizeFollower::SurfaceSizeFollower(SurfaceRoot& surface, runtime::QtReactHost& host)
    : SurfaceSizeFollower(surface.rootItem(), surface.surfaceId(), host, surface.adapter()) {}

SurfaceSizeFollower::SurfaceSizeFollower(QQuickItem& root, facebook::react::SurfaceId surfaceId,
                                         runtime::QtReactHost& host,
                                         fabric::ShadowViewMutationAdapter& adapter)
    : root_(root), surfaceId_(surfaceId), host_(host), adapter_(adapter) {
  const auto schedule = [this] { this->schedule(); };
  if (isContentItem(root)) {
    QWindow* window = root.window();
    connect(window, &QWindow::widthChanged, this, schedule);
    connect(window, &QWindow::heightChanged, this, schedule);
  } else {
    connect(&root, &QQuickItem::widthChanged, this, schedule);
    connect(&root, &QQuickItem::heightChanged, this, schedule);
  }
}

SurfaceSizeFollower::~SurfaceSizeFollower() = default;

void SurfaceSizeFollower::schedule() {
  // A resize changes width and height in two signals; lay out once, with the
  // final size, after both.
  if (pending_) return;
  pending_ = true;
  QMetaObject::invokeMethod(this, [this] { apply(); }, Qt::QueuedConnection);
}

void SurfaceSizeFollower::apply() {
  pending_ = false;
  const QSizeF size = surfaceSizeOf(root_);
  if (size.width() <= 0 || size.height() <= 0) return;
  const auto width = static_cast<float>(size.width());
  const auto height = static_cast<float>(size.height());
  host_.resizeSurface(surfaceId_, width, height);
  host_.setWindowSize(width, height, devicePixelRatioOf(root_));
  adapter_.surfaceResized();
}

}  // namespace rnqnx::embed
