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
  const QQuickItem& root = rootItem();
  if (isContentItem(root)) return QSizeF(root.window()->size());
  return root.size();
}

float SurfaceRoot::devicePixelRatio() const {
  const auto* window = rootItem().window();
  return window != nullptr ? static_cast<float>(window->devicePixelRatio()) : 1.0F;
}

SurfaceSizeFollower::SurfaceSizeFollower(SurfaceRoot& surface, runtime::QtReactHost& host)
    : surface_(surface), host_(host) {
  QQuickItem& root = surface_.rootItem();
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
  const QSizeF size = surface_.size();
  if (size.width() <= 0 || size.height() <= 0) return;
  const auto width = static_cast<float>(size.width());
  const auto height = static_cast<float>(size.height());
  host_.resizeSurface(surface_.surfaceId(), width, height);
  host_.setWindowSize(width, height, surface_.devicePixelRatio());
  surface_.adapter().surfaceResized();
}

}  // namespace rnqnx::embed
