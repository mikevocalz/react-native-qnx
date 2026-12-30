#include "react-native-qnx/fabric/QtTouchDispatcher.h"

#include <react/renderer/components/view/TouchEvent.h>
#include <react/renderer/components/view/primitives.h>

#include <QEvent>
#include <QList>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTouchEvent>
#if RNQNX_ENABLE_TABLET_INPUT
#include <QCoreApplication>
#endif

#include <algorithm>
#include <utility>

#if RNQNX_ENABLE_QT_RNSVG
#include <RnsvgItems.h>
#endif

namespace rnqnx::fabric {
namespace {

// Off by default. QT_LOGGING_RULES="rnqnx.input.debug=true" prints one line
// per contact phase with the React tag it reached, so a device receipt can
// tie a Screen event to the React view that received it.
Q_LOGGING_CATEGORY(lcInput, "rnqnx.input", QtWarningMsg)

using facebook::react::Touch;
using facebook::react::TouchEvent;

/// Builds the React Native touch payload from the current active set.
/// `changed` is the touch this event is about. `targetTouches` is every active
/// touch that started on the same view as `changed`.
TouchEvent makeTouchEvent(
    const QHash<int, Touch>& activeTouches,
    const Touch& changed) {
  TouchEvent event;
  for (auto it = activeTouches.cbegin(); it != activeTouches.cend(); ++it) {
    event.touches.insert(it.value());
    if (it.value().target == changed.target) {
      event.targetTouches.insert(it.value());
    }
  }
  event.changedTouches.insert(changed);
  return event;
}

#if RNQNX_ENABLE_TABLET_INPUT
// Qt sends proximity changes to the application, not the window. Never
// process other windows' input through this application-level filter.
class TabletProximityObserver final : public QObject {
 public:
  TabletProximityObserver(QObject& parent, std::function<void()> leave)
      : QObject(&parent), leave_(std::move(leave)) {
    if (auto* app = QCoreApplication::instance()) app->installEventFilter(this);
  }
  bool eventFilter(QObject* receiver, QEvent* event) override {
    if (event->type() == QEvent::TabletLeaveProximity &&
        receiver == QCoreApplication::instance()) leave_();
    return false;
  }

 private:
  std::function<void()> leave_;
};
#endif

}  // namespace

QtTouchDispatcher::QtTouchDispatcher(
    QtQuickMountingLayer& layer,
    QQuickItem& rootItem,
    bool enableInputLifecycle)
    : layer_(layer),
      rootItem_(rootItem),
      inputLifecycleEnabled_(enableInputLifecycle) {
#if RNQNX_ENABLE_TABLET_INPUT
  new TabletProximityObserver(*this, [this] {
    tablet_.cancel([this](auto phase, const auto& sample) { emitTablet(phase, sample); });
  });
#endif
}

void QtTouchDispatcher::setEventEmitter(
    Tag tag,
    std::shared_ptr<const facebook::react::TouchEventEmitter> emitter) {
  if (emitter == nullptr) {
    if (inputLifecycleEnabled_) {
      forgetTag(tag);
    } else {
      emitters_.remove(tag);
    }
    return;
  }
  emitters_.insert(tag, std::move(emitter));
}

void QtTouchDispatcher::cancelMouseTouch() {
  if (!mouseTouch_) {
    return;
  }
  const Touch touch = *mouseTouch_;
  mouseTouch_.reset();
  if (responderTag_ == activeTag_) {
    responderTag_ = -1;
  }
  activeTag_ = -1;
  const auto emitter = emitters_.value(touch.target);
  if (emitter != nullptr) {
    TouchEvent event;
    event.changedTouches.insert(touch);
    emitter->onTouchCancel(event);
    ++dispatchedCount_;
  }
}

void QtTouchDispatcher::forgetTag(Tag tag) {
#if RNQNX_ENABLE_TABLET_INPUT
  setTabletSurface(tag, false);
#endif
  // Clear capture before dispatch, while the old emitter still exists.
  if (inputLifecycleEnabled_ && responderTag_ == tag) {
    responderTag_ = -1;
  }
  if (activeTag_ == tag) {
    if (inputLifecycleEnabled_) {
      cancelMouseTouch();
    }
    activeTag_ = -1;
  }
  QList<Touch> cancelled;
  for (auto it = activeTouches_.begin(); it != activeTouches_.end();) {
    if (it.value().target == tag) {
      cancelled.append(it.value());
      it = activeTouches_.erase(it);
    } else {
      ++it;
    }
  }
  if (inputLifecycleEnabled_) {
    for (const Touch& touch : cancelled) {
      emitTouchEvent(touch, TouchKind::Cancel);
    }
  }
  emitters_.remove(tag);
}

void QtTouchDispatcher::setJsResponder(Tag tag, bool isResponder) {
  responderTag_ = isResponder ? tag : -1;
}

int QtTouchDispatcher::dispatchedCount() const {
  return dispatchedCount_;
}

void QtTouchDispatcher::addRootItem(QQuickItem& rootItem) {
  extraRoots_.append(QPointer<QQuickItem>(&rootItem));
}

void QtTouchDispatcher::addInputShield(QQuickItem& shield) {
  shields_.append(QPointer<QQuickItem>(&shield));
}

namespace {
bool visiblyContains(const QQuickItem* item, const QPointF& windowPoint) {
  if (item == nullptr || !item->isVisible()) return false;
  const QPointF local = item->mapFromScene(windowPoint);
  return local.x() >= 0 && local.y() >= 0 && local.x() < item->width() &&
         local.y() < item->height();
}
}  // namespace

namespace {
using facebook::react::PointerEventsMode;

PointerEventsMode pointerEventsOf(const QQuickItem* item) {
  const QVariant mode = item->property(kPointerEventsProperty);
  return mode.isValid() ? static_cast<PointerEventsMode>(mode.toInt()) : PointerEventsMode::Auto;
}

// The deepest visible item under the point, taking the topmost sibling at each
// level (paint order is z, then sibling order, which matches Qt's own stacking
// and lets the drawer's panel and scrim win by z).
//
// A mounted view's pointerEvents decides what can be returned, as in React
// Native: `none` hides the view and everything under it, `box-none` hides the
// view but not its subviews, `box-only` hides the subviews but not the view.
// When a view is passed over, the search goes on with the siblings below it.
// `ownerIsTarget` carries that answer down to the items a view's QML type
// creates inside itself (a Rectangle for the background, a Flickable's content
// item): they stand for the view that owns them.
const QQuickItem* deepestItemAt(const QtQuickMountingLayer& layer, const QQuickItem* current,
                                const QPointF& windowPoint, bool ownerIsTarget = true) {
  QList<QQuickItem*> children = current->childItems();
  std::stable_sort(children.begin(), children.end(),
                   [](const QQuickItem* a, const QQuickItem* b) { return a->z() < b->z(); });
  for (auto iterator = children.crbegin(); iterator != children.crend(); ++iterator) {
    QQuickItem* child = *iterator;
    // Native decoration layers must not obscure React input targets.
    if (child->property("rnqnxInputTransparent").toBool() ||
        !visiblyContains(child, windowPoint)) continue;
#if RNQNX_ENABLE_QT_RNSVG
    // The element items of an <Svg> are structural: they draw nothing and the
    // <Svg> resolves its own elements. They stay in the tree so live views
    // under a <ForeignObject> can be reached through them, but a point that
    // lands on no such view must not stop on an element item.
    if (const auto* element = qobject_cast<const views::RnsvgElementItem*>(child)) {
      // pointerEvents none or box-only, and display:none, shield the live
      // views below this element (and so on up through ancestor groups).
      if (!element->passesTouchesToChildren()) continue;
      if (const QQuickItem* inner = deepestItemAt(layer, child, windowPoint)) return inner;
      continue;
    }
#endif
    const bool mounted = layer.isMounted(child);
    const PointerEventsMode mode = mounted ? pointerEventsOf(child) : PointerEventsMode::Auto;
    if (mode == PointerEventsMode::None) continue;
    const bool childIsTarget = mounted ? mode != PointerEventsMode::BoxNone : ownerIsTarget;
    if (mode != PointerEventsMode::BoxOnly) {
      if (const QQuickItem* inner = deepestItemAt(layer, child, windowPoint, childIsTarget)) {
        return inner;
      }
    }
    if (childIsTarget) return child;
  }
  return nullptr;
}
}  // namespace

bool QtTouchDispatcher::inputShielded(const QPointF& windowPoint) const {
  for (const auto& shield : shields_) if (visiblyContains(shield.data(), windowPoint)) return true;
  return false;
}

QPointF QtTouchDispatcher::pagePointForTag(Tag tag, const QPointF& windowPoint) const {
  for (auto* item = layer_.itemForTag(tag); item; item = item->parentItem()) {
    if (item == &rootItem_) return item->mapFromScene(windowPoint);
    for (const auto& extra : extraRoots_) if (item == extra.data()) return item->mapFromScene(windowPoint);
  }
  return rootItem_.mapFromScene(windowPoint);
}

bool QtTouchDispatcher::isOwnRoot(const QQuickItem* item) const {
  if (item == &rootItem_) return true;
  for (const auto& extra : extraRoots_) if (item == extra.data()) return true;
  return false;
}

namespace {
bool takesPointerInput(const QQuickItem* item) {
  return item->acceptedMouseButtons() != Qt::NoButton || item->acceptTouchEvents();
}
}  // namespace

// The topmost item under the point, in paint order, that takes pointer input
// or is one of this surface's roots. Children with negative z paint below
// their parent, the rest above it in z then sibling order.
const QQuickItem* QtTouchDispatcher::topmostInputItem(const QQuickItem* item,
                                                       const QPointF& windowPoint) const {
  if (!item->isVisible() || !item->isEnabled()) return nullptr;
  const bool inside = visiblyContains(item, windowPoint);
  if (isOwnRoot(item)) return inside ? item : nullptr;
  if (item->clip() && !inside) return nullptr;
  QList<QQuickItem*> children = item->childItems();
  std::stable_sort(children.begin(), children.end(),
                   [](const QQuickItem* a, const QQuickItem* b) { return a->z() < b->z(); });
  for (auto it = children.crbegin(); it != children.crend() && (*it)->z() >= 0; ++it) {
    if (const QQuickItem* hit = topmostInputItem(*it, windowPoint)) return hit;
  }
  if (inside && takesPointerInput(item)) return item;
  for (auto it = children.crbegin(); it != children.crend(); ++it) {
    if ((*it)->z() >= 0) continue;
    if (const QQuickItem* hit = topmostInputItem(*it, windowPoint)) return hit;
  }
  return nullptr;
}

void QtTouchDispatcher::setRequiresTopmostRoot(bool required) {
  requiresTopmostRoot_ = required;
}

Tag QtTouchDispatcher::hitTest(const QPointF& windowPoint) const {
  if (inputShielded(windowPoint)) return -1;
  // A surface added later (LogBox) is drawn above the app's.
  const QQuickItem* root = &rootItem_;
  for (auto it = extraRoots_.crbegin(); it != extraRoots_.crend(); ++it) {
    if (visiblyContains(it->data(), windowPoint)) {
      root = it->data();
      break;
    }
  }
  // A view laid out outside its surface is still in the item tree, but the
  // surface's rectangle bounds what it owns: a point outside belongs to
  // whatever else the window shows there.
  // A window's content item can lag the window's size before it is shown,
  // and it covers the whole window anyway, so only other roots are bounded.
  const bool rootIsContentItem =
      root->window() != nullptr && root == root->window()->contentItem();
  if (!rootIsContentItem && !visiblyContains(root, windowPoint)) return -1;
  // In a scene another application owns, an item of that scene drawn above
  // the surface takes the press, as Qt would deliver it.
  if (requiresTopmostRoot_ && rootItem_.window() != nullptr &&
      !isOwnRoot(topmostInputItem(rootItem_.window()->contentItem(), windowPoint))) {
    return -1;
  }
  // Walk down from the root taking the last (topmost) child that contains the
  // point, which matches Qt's own stacking order.
  const QQuickItem* target = deepestItemAt(layer_, root, windowPoint);
  if (target == nullptr) {
    return -1;
  }

#if RNQNX_ENABLE_QT_RNSVG
  // An <Svg> paints its whole element tree into one item, so geometry alone
  // cannot tell its elements apart. Ask it which responsible element, if any,
  // is under the point; otherwise the <Svg> view itself is the target.
  if (const auto* svg = qobject_cast<const views::RnsvgRootItem*>(target)) {
    if (const auto* element = svg->hitElement(svg->mapFromScene(windowPoint))) {
      // Only an element with a registered emitter can take the touch; if it
      // has none, the <Svg> view keeps the press as before.
      for (auto it = emitters_.constBegin(); it != emitters_.constEnd(); ++it) {
        if (layer_.itemForTag(it.key()) == element) {
          target = element;
          break;
        }
      }
    }
  }
#endif

  // Reverse-map the item to its tag. The registry is small — one entry per
  // mounted view — and this runs once per pointer event.
  for (const QQuickItem* candidate = target; candidate != root;
       candidate = candidate->parentItem()) {
    if (candidate == nullptr) {
      break;
    }
    for (auto iterator = emitters_.constBegin(); iterator != emitters_.constEnd();
         ++iterator) {
      if (layer_.itemForTag(iterator.key()) == candidate) {
        return iterator.key();
      }
    }
    if (!inputLifecycleEnabled_) {
      break;
    }
  }
  return -1;
}

void QtTouchDispatcher::emitTouchEvent(const Touch& changed, TouchKind kind) {
  const auto emitter = emitters_.value(changed.target);
  if (emitter == nullptr) {
    return;
  }

  const TouchEvent touchEvent = makeTouchEvent(activeTouches_, changed);
  qCDebug(lcInput).nospace() << "touch "
      << (kind == TouchKind::Start ? "start" : kind == TouchKind::Move ? "move"
          : kind == TouchKind::End ? "end" : "cancel")
      << " id=" << changed.identifier << " tag=" << changed.target
      << " page=" << changed.pagePoint.x << "," << changed.pagePoint.y
      << " active=" << activeTouches_.size();
  switch (kind) {
    case TouchKind::Start:
      emitter->onTouchStart(touchEvent);
      break;
    case TouchKind::Move:
      emitter->onTouchMove(touchEvent);
      break;
    case TouchKind::End:
      emitter->onTouchEnd(touchEvent);
      break;
    case TouchKind::Cancel:
      emitter->onTouchCancel(touchEvent);
      break;
  }
  ++dispatchedCount_;
}

#if RNQNX_ENABLE_TABLET_INPUT
std::shared_ptr<QtTouchDispatcher::TabletSink> QtTouchDispatcher::bindTablet(TabletSink sink) {
  tablet_ = {};
  auto binding = std::make_shared<TabletSink>(std::move(sink));
  tabletSink_ = binding;
  return binding;
}

void QtTouchDispatcher::setTabletSurface(Tag tag, bool enabled) {
  if (enabled) {
    tabletSurfaces_.insert(tag);
  } else if (tabletSurfaces_.remove(tag) &&
             ((tablet_.contact && tablet_.contact->tag == tag) ||
              (tablet_.hover && tablet_.hover->tag == tag))) {
    tablet_.cancel([this](auto phase, const auto& sample) { emitTablet(phase, sample); });
  }
}

void QtTouchDispatcher::emitTablet(const char* phase, const TabletSample& sample) {
  if (auto sink = tabletSink_.lock()) {
    const auto axis = [](std::optional<double> value) {
      return value ? folly::dynamic(*value) : folly::dynamic(nullptr);
    };
    (*sink)(folly::dynamic::object("target", sample.tag)("phase", phase)
        ("kind", "pen")("pointerId", -2)("x", sample.x)("y", sample.y)
        ("timestampMs", static_cast<double>(sample.timestampMs))("buttons", sample.buttons)
        ("pressure", axis(sample.pressure))("tiltX", axis(sample.tiltX))("tiltY", axis(sample.tiltY)));
  }
}

bool QtTouchDispatcher::handleTablet(QEvent* event) {
  if (tabletSink_.expired() || tabletSurfaces_.isEmpty()) return false;
  const auto send = [this](auto phase, const auto& sample) { emitTablet(phase, sample); };
  const auto type = event->type();
  if (type == QEvent::WindowDeactivate || type == QEvent::Hide ||
      type == QEvent::TabletLeaveProximity || type == QEvent::Close) {
    tablet_.cancel(send);
    return false;
  }
  if (type == QEvent::Leave) tablet_.leave(send);
  if (type != QEvent::TabletPress && type != QEvent::TabletMove &&
      type != QEvent::TabletRelease) return false;

  const auto& pen = *static_cast<QTabletEvent*>(event);
  const bool down = type == QEvent::TabletPress;
  const bool up = type == QEvent::TabletRelease;
  if (down) tablet_.cancel(send);
  const bool captured = tablet_.contact.has_value();
  if (up && !captured) return false;
  const auto scene = pen.position();
  if (inputShielded(scene)) {
    tablet_.cancel(send);
    return false;
  }
  const auto tag = captured ? tablet_.contact->tag : hitTest(scene);
  auto* item = tabletSurfaces_.contains(tag) ? layer_.itemForTag(tag) : nullptr;
  if (!item || !item->isVisible() || !item->isEnabled()) {
    tablet_.cancel(send);
    return false;
  }
  const auto position = item->mapFromScene(scene);
  if (!std::isfinite(position.x()) || !std::isfinite(position.y())) {
    tablet_.cancel(send);
    return false;
  }
  const auto sample = TabletSample::fromEvent(tag, position, pen);
  if (down) tablet_.begin(sample, send);
  else if (captured) tablet_.update(sample, up, send);
  else tablet_.updateHover(sample, send);
  // Prevent a synthetic mouse gesture for a tablet event handled by this surface.
  event->accept();
  return true;
}
#endif

bool QtTouchDispatcher::eventFilter(QObject* watched, QEvent* event) {
#if RNQNX_ENABLE_TABLET_INPUT
  if (handleTablet(event)) return true;
#endif
  const auto type = event->type();

  if (inputLifecycleEnabled_ && type == QEvent::TouchCancel) {
    const auto cancelled = std::exchange(activeTouches_, {});
    responderTag_ = -1;
    for (const Touch& touch : cancelled) {
      emitTouchEvent(touch, TouchKind::Cancel);
    }
    return QObject::eventFilter(watched, event);
  }
  if (inputLifecycleEnabled_ &&
      (type == QEvent::WindowDeactivate || type == QEvent::UngrabMouse)) {
    cancelMouseTouch();
    if (activeTouches_.isEmpty()) {
      responderTag_ = -1;
    }
    if (type == QEvent::WindowDeactivate) {
      const auto cancelled = std::exchange(activeTouches_, {});
      responderTag_ = -1;
      for (const Touch& touch : cancelled) {
        emitTouchEvent(touch, TouchKind::Cancel);
      }
    }
    return QObject::eventFilter(watched, event);
  }

  // Classic single-pointer mouse path. Keeping it means desktop tests and
  // pointer-only devices continue to work without synthesising touch events.
  if (type == QEvent::MouseButtonPress || type == QEvent::MouseMove ||
      type == QEvent::MouseButtonRelease) {
    auto* mouseEvent = static_cast<QMouseEvent*>(event);
    // A touch the window does not accept comes back from QGuiApplication as a
    // synthesized left-button press, move and release
    // (AA_SynthesizeMouseForUnhandledTouchEvents). The touch branch below has
    // already sent that contact to React, so dispatching the copy would start
    // a second touch on the same view.
    if (mouseEvent->source() != Qt::MouseEventNotSynthesized) {
      qCDebug(lcInput) << "skip synthesized mouse" << type << mouseEvent->position();
      return QObject::eventFilter(watched, event);
    }
    const QPointF windowPoint = mouseEvent->position();
    const double timestampSeconds =
        static_cast<double>(mouseEvent->timestamp()) / 1000.0;

    if (type == QEvent::MouseButtonPress) {
      if (inputLifecycleEnabled_ &&
          (mouseEvent->button() != Qt::LeftButton || mouseTouch_)) {
        return QObject::eventFilter(watched, event);
      }
      if (inputLifecycleEnabled_ && inputShielded(windowPoint))
        return QObject::eventFilter(watched, event);
      activeTag_ = hitTest(windowPoint);
    } else if (inputLifecycleEnabled_ &&
               (!mouseTouch_ ||
                (type == QEvent::MouseButtonRelease &&
                 mouseEvent->button() != Qt::LeftButton))) {
      return QObject::eventFilter(watched, event);
    }

    // A claimed responder wins over the hit test for the rest of the gesture.
    if (responderTag_ >= 0) {
      activeTag_ = responderTag_;
    }

    if (activeTag_ < 0) {
      return QObject::eventFilter(watched, event);
    }

    const auto emitter = emitters_.value(activeTag_);
    QQuickItem* item = layer_.itemForTag(activeTag_);
    if (emitter == nullptr || item == nullptr) {
      if (inputLifecycleEnabled_) {
        cancelMouseTouch();
      }
      activeTag_ = -1;
      return QObject::eventFilter(watched, event);
    }

    Touch touch;
    touch.identifier = 0;
    touch.target = activeTag_;
    const auto page = pagePointForTag(touch.target, windowPoint);
    const auto screen = inputLifecycleEnabled_ ? mouseEvent->globalPosition() : page;
    touch.pagePoint = {
        .x = static_cast<facebook::react::Float>(page.x()),
        .y = static_cast<facebook::react::Float>(page.y())};
    touch.screenPoint = {
        .x = static_cast<facebook::react::Float>(screen.x()),
        .y = static_cast<facebook::react::Float>(screen.y())};
    touch.offsetPoint = {
        .x = static_cast<facebook::react::Float>(
            item->mapFromScene(windowPoint).x()),
        .y = static_cast<facebook::react::Float>(
            item->mapFromScene(windowPoint).y())};
    touch.timestamp = static_cast<facebook::react::Float>(timestampSeconds);
    if (inputLifecycleEnabled_) {
      touch.timeStamp = facebook::react::HighResTimeStamp::fromDOMHighResTimeStamp(
          static_cast<double>(mouseEvent->timestamp()));
    }
    touch.force = 1.0F;
    mouseTouch_ = touch;

    // `touches`/`targetTouches` contain only active contacts. On release the
    // ending contact belongs solely in changedTouches, exactly as in the
    // multi-touch path below. Otherwise React never releases its responder.
    TouchEvent touchEvent;
    touchEvent.changedTouches = {touch};
    if (type != QEvent::MouseButtonRelease) {
      touchEvent.touches = {touch};
      touchEvent.targetTouches = {touch};
    }

    qCDebug(lcInput).nospace() << "mouse "
        << (type == QEvent::MouseButtonPress ? "start" : type == QEvent::MouseMove ? "move" : "end")
        << " tag=" << activeTag_ << " page=" << windowPoint.x() << "," << windowPoint.y();
    switch (type) {
      case QEvent::MouseButtonPress:
        emitter->onTouchStart(touchEvent);
        break;
      case QEvent::MouseMove:
        emitter->onTouchMove(touchEvent);
        break;
      case QEvent::MouseButtonRelease:
        activeTag_ = -1;
        mouseTouch_.reset();
        emitter->onTouchEnd(touchEvent);
        break;
      default:
        break;
    }

    ++dispatchedCount_;
    return QObject::eventFilter(watched, event);
  }

  if (type != QEvent::TouchBegin && type != QEvent::TouchUpdate &&
      type != QEvent::TouchEnd) {
    return QObject::eventFilter(watched, event);
  }

  auto* touchEvent = static_cast<QTouchEvent*>(event);
  const double timestampSeconds =
      static_cast<double>(touchEvent->timestamp()) / 1000.0;

  for (const QEventPoint& point : touchEvent->points()) {
    const QPointF scenePos = point.scenePosition();
    const int id = point.id();

    switch (point.state()) {
      case QEventPoint::Pressed: {
        if (inputLifecycleEnabled_ && inputShielded(scenePos)) continue;
        Tag target = hitTest(scenePos);
        if (responderTag_ >= 0) {
          target = responderTag_;
        }
        if (target < 0) {
          continue;
        }
        QQuickItem* item = layer_.itemForTag(target);
        if (item == nullptr) {
          continue;
        }
        Touch touch;
        touch.identifier = id;
        touch.target = target;
        const auto page = pagePointForTag(touch.target, scenePos);
        const auto screen = inputLifecycleEnabled_ ? point.globalPosition() : page;
        touch.pagePoint = {
            .x = static_cast<facebook::react::Float>(page.x()),
            .y = static_cast<facebook::react::Float>(page.y())};
        touch.screenPoint = {
            .x = static_cast<facebook::react::Float>(screen.x()),
            .y = static_cast<facebook::react::Float>(screen.y())};
        touch.offsetPoint = {
            .x = static_cast<facebook::react::Float>(
                item->mapFromScene(scenePos).x()),
            .y = static_cast<facebook::react::Float>(
                item->mapFromScene(scenePos).y())};
        touch.timestamp =
            static_cast<facebook::react::Float>(timestampSeconds);
        if (inputLifecycleEnabled_) {
          touch.timeStamp = facebook::react::HighResTimeStamp::fromDOMHighResTimeStamp(
              static_cast<double>(touchEvent->timestamp()));
        }
        touch.force = 1.0F;
        activeTouches_.insert(id, touch);
        emitTouchEvent(touch, TouchKind::Start);
        break;
      }
      case QEventPoint::Updated: {
        auto it = activeTouches_.find(id);
        if (it == activeTouches_.end()) {
          continue;
        }
        QQuickItem* item = layer_.itemForTag(it.value().target);
        if (item == nullptr) {
          continue;
        }
        Touch& touch = it.value();
        const auto page = pagePointForTag(touch.target, scenePos);
        const auto screen = inputLifecycleEnabled_ ? point.globalPosition() : page;
        touch.pagePoint = {
            .x = static_cast<facebook::react::Float>(page.x()),
            .y = static_cast<facebook::react::Float>(page.y())};
        touch.screenPoint = {
            .x = static_cast<facebook::react::Float>(screen.x()),
            .y = static_cast<facebook::react::Float>(screen.y())};
        touch.offsetPoint = {
            .x = static_cast<facebook::react::Float>(
                item->mapFromScene(scenePos).x()),
            .y = static_cast<facebook::react::Float>(
                item->mapFromScene(scenePos).y())};
        touch.timestamp =
            static_cast<facebook::react::Float>(timestampSeconds);
        if (inputLifecycleEnabled_) {
          touch.timeStamp = facebook::react::HighResTimeStamp::fromDOMHighResTimeStamp(
              static_cast<double>(touchEvent->timestamp()));
        }
        emitTouchEvent(touch, TouchKind::Move);
        break;
      }
      case QEventPoint::Released: {
        auto it = activeTouches_.find(id);
        if (it == activeTouches_.end()) {
          continue;
        }
        Touch touch = it.value();
        if (inputLifecycleEnabled_) {
          const auto page = pagePointForTag(touch.target, scenePos);
          const auto screen = point.globalPosition();
          touch.pagePoint = {
              .x = static_cast<facebook::react::Float>(page.x()),
              .y = static_cast<facebook::react::Float>(page.y())};
          touch.screenPoint = {
              .x = static_cast<facebook::react::Float>(screen.x()),
              .y = static_cast<facebook::react::Float>(screen.y())};
          if (QQuickItem* item = layer_.itemForTag(touch.target)) {
            const QPointF local = item->mapFromScene(scenePos);
            touch.offsetPoint = {
                .x = static_cast<facebook::react::Float>(local.x()),
                .y = static_cast<facebook::react::Float>(local.y())};
          }
          touch.timestamp =
              static_cast<facebook::react::Float>(timestampSeconds);
          touch.timeStamp = facebook::react::HighResTimeStamp::fromDOMHighResTimeStamp(
              static_cast<double>(touchEvent->timestamp()));
        }
        activeTouches_.erase(it);
        emitTouchEvent(touch, TouchKind::End);
        break;
      }
      default:
        break;
    }
  }

  return QObject::eventFilter(watched, event);
}

}  // namespace rnqnx::fabric
