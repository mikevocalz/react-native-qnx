// SPDX-License-Identifier: MIT
#pragma once

#include <QObject>
#include <QPointer>
#include <QPropertyAnimation>

#include <vector>

class QQuickItem;

namespace rnqnx::fabric {

/// Where `snapToInterval` points sit relative to the viewport, as React
/// Native's `snapToAlignment`.
enum class SnapAlignment { Start, Center, End };

/// ScrollView props that change how a Flickable moves, as the host applies them.
struct ScrollBehavior {
  bool horizontal{false};
  bool scrollEnabled{true};
  bool pagingEnabled{false};
  double snapToInterval{0};
  std::vector<double> snapToOffsets;
  bool snapToStart{true};
  bool snapToEnd{true};
  /// Applies to `snapToInterval` only, as on iOS.
  SnapAlignment snapToAlignment{SnapAlignment::Start};
  /// When true a flick stops at the next snap point from where it was
  /// released, however fast it was.
  bool disableIntervalMomentum{false};
  /// React Native's per-millisecond velocity multiplier: 0.998 is `normal`,
  /// 0.99 is `fast`.
  double decelerationRate{0.998};

  bool snaps() const { return pagingEnabled || snapToInterval > 0 || !snapToOffsets.empty(); }
};

/// Qt's Flickable stops with constant deceleration (px/s^2); React Native's
/// decelerationRate is an exponential decay per millisecond. They are matched
/// on stopping distance for a 2000 px/s flick: 0.998 gives about 2000 px/s^2
/// and 0.99 about 10000 px/s^2.
double flickDecelerationFor(double decelerationRate);

/// Where a scroll at `current` (along the scroll axis) should come to rest.
/// `direction` is the sign of the user's last movement, 0 for none. `maxOffset`
/// is the largest offset the content allows. Returns `current` when the
/// position is in a free region (before the first offset with
/// `snapToStart: false`, or after the last with `snapToEnd: false`).
double snapTargetFor(const ScrollBehavior& behavior, double current, int direction, double viewport,
                     double maxOffset);

/// Where a flick released at `current` with `velocity` (px/s along the scroll
/// axis, positive towards larger offsets) should come to rest, given the
/// Flickable's `deceleration` (px/s^2). Unless `disableIntervalMomentum` is set,
/// the stopping point the flick would reach is projected and the snap point
/// nearest it is chosen, but never one short of the next point in `direction`.
double flickSnapTargetFor(const ScrollBehavior& behavior, double current, double velocity, double deceleration,
                          int direction, double viewport, double maxOffset);

/// Applies ScrollBehavior to one Flickable and snaps it when movement ends.
///
/// `scrollEnabled` sets `interactive`; `horizontal` locks
/// `flickableDirection`; `decelerationRate` sets `flickDeceleration`. With
/// snapping on (`snapToOffsets`, `snapToInterval` or `pagingEnabled`), a flick
/// is cancelled as it starts and the content eases to the next snap point in
/// the drag's direction, or, when built with RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM,
/// to the point flickSnapTargetFor picks; a drag or wheel movement that ends without a flick
/// eases to the nearest point. Parented to the Flickable.
class QtScrollSnap final : public QObject {
  Q_OBJECT

 public:
  explicit QtScrollSnap(QQuickItem* flickable);

  void apply(const ScrollBehavior& behavior);

 private Q_SLOTS:
  void onDragStarted();
  void onFlickStarted();
  void onMovementEnded();

 private:
  double offset() const;
  double viewport() const;
  double maxOffset() const;
  void snapTo(int direction);
  void animateTo(double target);

  QPointer<QQuickItem> flickable_;
  ScrollBehavior behavior_;
  double dragStartOffset_{0};
  QPropertyAnimation animation_;
};

}  // namespace rnqnx::fabric
