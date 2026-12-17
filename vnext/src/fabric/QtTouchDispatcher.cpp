#include "react-native-qnx/fabric/QtTouchDispatcher.h"

#include <react/renderer/components/view/TouchEvent.h>

#include <QEvent>
#include <QList>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QQuickItem>
#include <QTouchEvent>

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

}  // namespace

QtTouchDispatcher::QtTouchDispatcher(
    QtQuickMountingLayer& layer,
    QQuickItem& rootItem,
    bool enableInputLifecycle)
    : layer_(layer),
      rootItem_(rootItem),
      inputLifecycleEnabled_(enableInputLifecycle) {}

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
// The deepest visible item under the point, taking the topmost sibling at each
// level (paint order is z, then sibling order, which matches Qt's own stacking
// and lets the drawer's panel and scrim win by z).
const QQuickItem* deepestItemAt(const QQuickItem* current, const QPointF& windowPoint) {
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
      if (const QQuickItem* inner = deepestItemAt(child, windowPoint)) return inner;
      continue;
    }
#endif
    if (const QQuickItem* inner = deepestItemAt(child, windowPoint)) return inner;
    return child;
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
  // Walk down from the root taking the last (topmost) child that contains the
  // point, which matches Qt's own stacking order.
  const QQuickItem* target = deepestItemAt(root, windowPoint);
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

bool QtTouchDispatcher::eventFilter(QObject* watched, QEvent* event) {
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
    const auto page = inputLifecycleEnabled_ ? pagePointForTag(touch.target, windowPoint) : windowPoint;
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
        const auto page = inputLifecycleEnabled_ ? pagePointForTag(touch.target, scenePos) : scenePos;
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
        const auto page = inputLifecycleEnabled_ ? pagePointForTag(touch.target, scenePos) : scenePos;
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
