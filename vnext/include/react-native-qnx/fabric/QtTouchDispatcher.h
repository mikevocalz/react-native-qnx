#pragma once

#include "react-native-qnx/fabric/QtQuickMountingLayer.h"

#include <react/renderer/components/view/TouchEventEmitter.h>

#if RNQNX_ENABLE_TABLET_INPUT
#include "react-native-qnx/fabric/QtTabletInput.h"
#include <folly/dynamic.h>
#include <QSet>
#include <functional>
#endif

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>

#include <react/renderer/components/view/TouchEvent.h>

#include <memory>
#include <optional>

QT_BEGIN_NAMESPACE
class QQuickItem;
QT_END_NAMESPACE

namespace rnqnx::fabric {

/// Dynamic property the mutation adapter sets on a mounted item whose
/// `ViewProps::pointerEvents` is not `auto`. The value is the
/// `facebook::react::PointerEventsMode` as an int; an `auto` view has no such
/// property. The hit test reads it.
inline constexpr char kPointerEventsProperty[] = "rnqnxPointerEvents";

/// Turns Qt pointer events into React Native touch events.
///
/// React Native has no generic implementation of this: Android reads Choreographer
/// -driven motion events and Apple reads UIKit touches. Qt delivers pointer
/// events to the window, so this filters them there, hit-tests down to the
/// deepest mounted item, and calls the shadow view's `TouchEventEmitter`
/// (`components/view/TouchEventEmitter.h:28-31`).
///
/// Mouse and multi-touch contacts are captured until release. The opt-in input
/// lifecycle mode adds cancellation and terminal-coordinate fixes. The JS
/// responder can select the target; gesture recognition is not provided.
class QtTouchDispatcher final : public QObject {
 public:
  QtTouchDispatcher(
      QtQuickMountingLayer& layer,
      QQuickItem& rootItem,
      bool enableInputLifecycle =
#if defined(RNQNX_ENABLE_INPUT_LIFECYCLE) && RNQNX_ENABLE_INPUT_LIFECYCLE
          true
#else
          false
#endif
  );

  /// Associates a tag with the shadow view's emitter. The adapter calls this as
  /// mutations arrive; a null emitter unregisters.
  void setEventEmitter(
      Tag tag,
      std::shared_ptr<const facebook::react::TouchEventEmitter> emitter);
  void forgetTag(Tag tag);

#if RNQNX_ENABLE_TABLET_INPUT
  using TabletSink = std::function<void(folly::dynamic)>;
  // The playground owns this token for the lifetime of its JS host.
  [[nodiscard]] std::shared_ptr<TabletSink> bindTablet(TabletSink sink);
  void setTabletSurface(Tag tag, bool enabled);
#endif

  /// React Native tells the platform which view has claimed the JavaScript
  /// responder (`SchedulerDelegate::schedulerDidSetIsJSResponder`). While one is
  /// set, subsequent pointer events go to it rather than to whatever is under
  /// the pointer, which is what makes a drag that leaves the view still end on
  /// it.
  void setJsResponder(Tag tag, bool isResponder);

  /// Adds the root item of another React surface (the development LogBox).
  /// While it is visible, a press inside it is hit-tested there first and
  /// never reaches the views underneath.
  void addRootItem(QQuickItem& rootItem);

  /// A native item drawn over the React surface (the development menu and
  /// error screen). While it is visible, presses inside it are left to Qt
  /// Quick and not dispatched to React.
  void addInputShield(QQuickItem& shield);

  /// For a surface inside a scene another application draws (ReactRoot): a
  /// press reaches React only when no item of that scene that takes pointer
  /// input is drawn above the surface at that point. The root item must take
  /// pointer input itself. Off by default, where the surface is the window.
  void setRequiresTopmostRoot(bool required);

  /// Number of touch events delivered, so a test can tell "no handler ran" from
  /// "no event was dispatched".
  int dispatchedCount() const;

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

 private:
  /// Deepest mounted item containing \a windowPoint, or -1.
  Tag hitTest(const QPointF& windowPoint) const;
  bool inputShielded(const QPointF& windowPoint) const;
  QPointF pagePointForTag(Tag tag, const QPointF& windowPoint) const;
  bool isOwnRoot(const QQuickItem* item) const;
  const QQuickItem* topmostInputItem(const QQuickItem* item, const QPointF& windowPoint) const;

  enum class TouchKind { Start, Move, End, Cancel };
  void cancelMouseTouch();
  void emitTouchEvent(
      const facebook::react::Touch& changed,
      TouchKind kind);

  QtQuickMountingLayer& layer_;
  QQuickItem& rootItem_;
  // Guarded: the development client that owns these may go first at exit.
  QList<QPointer<QQuickItem>> extraRoots_;
  QList<QPointer<QQuickItem>> shields_;
  QHash<Tag, std::shared_ptr<const facebook::react::TouchEventEmitter>>
      emitters_;
  QHash<int, facebook::react::Touch> activeTouches_;
  const bool inputLifecycleEnabled_;
  bool requiresTopmostRoot_{false};
  Tag activeTag_{-1};
  std::optional<facebook::react::Touch> mouseTouch_;
  Tag responderTag_{-1};
  int dispatchedCount_{0};
#if RNQNX_ENABLE_TABLET_INPUT
  bool handleTablet(QEvent* event);
  void emitTablet(const char* phase, const TabletSample& sample);
  std::weak_ptr<TabletSink> tabletSink_;
  QSet<Tag> tabletSurfaces_;
  TabletTracking tablet_;
#endif
};

}  // namespace rnqnx::fabric
