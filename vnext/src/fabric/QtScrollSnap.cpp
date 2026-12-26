// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtScrollSnap.h"

#include <QQuickItem>

#include <algorithm>
#include <cmath>

#ifndef RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM
#define RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM 0
#endif

namespace rnqnx::fabric {

namespace {
// QQuickFlickable::FlickableDirection.
constexpr int kHorizontalFlick = 1;
constexpr int kVerticalFlick = 2;
constexpr int kSnapDurationMs = 250;
// Points closer than this count as the same position.
constexpr double kEpsilon = 0.5;

double alignmentShift(const ScrollBehavior& behavior, double viewport, double interval) {
  // iOS applies snapToAlignment to snapToInterval only, not to paging.
  if (behavior.snapToInterval <= 0 || !std::isfinite(viewport)) return 0;
  switch (behavior.snapToAlignment) {
    case SnapAlignment::Center:
      return (viewport - interval) / 2;
    case SnapAlignment::End:
      return viewport - interval;
    case SnapAlignment::Start:
      break;
  }
  return 0;
}
}  // namespace

double flickDecelerationFor(double decelerationRate) {
  if (!std::isfinite(decelerationRate) || decelerationRate <= 0 || decelerationRate >= 1) {
    decelerationRate = 0.998;
  }
  // Exponential decay v(t) = v0 * r^t (t in ms) stops after v0 / -ln(r) px
  // (v0 in px/ms). Constant deceleration a stops after v0^2 / 2a. Equal at
  // v0 = 2000 px/s gives a = 1e6 * -ln(r) px/s^2.
  return 1e6 * -std::log(decelerationRate);
}

double snapTargetFor(const ScrollBehavior& behavior, double current, int direction, double viewport,
                     double maxOffset) {
  if (!std::isfinite(current) || !std::isfinite(maxOffset)) return current;
  maxOffset = std::max(0.0, maxOffset);
  std::vector<double> points;
  if (!behavior.snapToOffsets.empty()) {
    std::vector<double> offsets = behavior.snapToOffsets;
    std::erase_if(offsets, [](double offset) { return !std::isfinite(offset); });
    if (offsets.empty()) return current;
    std::sort(offsets.begin(), offsets.end());
    if (!behavior.snapToStart && current < offsets.front() - kEpsilon) return current;
    if (!behavior.snapToEnd && current > offsets.back() + kEpsilon) return current;
    points = offsets;
    if (behavior.snapToStart) points.push_back(0);
    if (behavior.snapToEnd) points.push_back(maxOffset);
  } else {
    const double interval = behavior.snapToInterval > 0 ? behavior.snapToInterval
                            : behavior.pagingEnabled   ? viewport
                                                       : 0;
    if (!std::isfinite(interval) || interval <= 0) return current;
    // Grid points are k * interval - shift: snapToAlignment moves them so an
    // interval-wide item lines up with the viewport's start, centre or end.
    const double shift = alignmentShift(behavior, viewport, interval);
    // Distance from `offset` back to the grid point at or below it. There may
    // be billions of points (or more than floating-point precision can
    // enumerate), so neighbours are computed directly; fmod avoids overflow
    // from dividing a large offset by a tiny interval.
    const auto below = [&](double offset) {
      double r = std::fmod(offset + shift, interval);
      if (r < 0) r += interval;
      return r;
    };
    if (direction > 0) {
      const double threshold = current + kEpsilon;
      if (threshold < 0) return 0;
      if (threshold >= maxOffset) return maxOffset;
      return std::min(maxOffset, std::max(0.0, threshold - below(threshold) + interval));
    }
    if (direction < 0) {
      const double threshold = current - kEpsilon;
      if (threshold <= 0) return 0;
      if (threshold > maxOffset) return maxOffset;
      const double r = below(threshold);
      return std::max(0.0, std::min(maxOffset, threshold - (r == 0 ? interval : r)));
    }
    const double clamped = std::clamp(current, 0.0, maxOffset);
    const double lowerPoint = clamped - below(clamped);
    // The content's ends count as snap points, as when iOS clamps a target.
    const double lower = std::max(0.0, lowerPoint);
    const double upper = std::min(maxOffset, lowerPoint + interval);
    return clamped - lower <= upper - clamped ? lower : upper;
  }
  for (double& p : points) p = std::clamp(p, 0.0, maxOffset);
  std::sort(points.begin(), points.end());

  if (direction > 0) {
    const auto next = std::find_if(points.begin(), points.end(), [&](double p) { return p > current + kEpsilon; });
    return next != points.end() ? *next : points.back();
  }
  if (direction < 0) {
    const auto prev = std::find_if(points.rbegin(), points.rend(), [&](double p) { return p < current - kEpsilon; });
    return prev != points.rend() ? *prev : points.front();
  }
  double best = points.front();
  for (double p : points) {
    if (std::abs(p - current) < std::abs(best - current)) best = p;
  }
  return best;
}

double flickSnapTargetFor(const ScrollBehavior& behavior, double current, double velocity, double deceleration,
                          int direction, double viewport, double maxOffset) {
  const double next = snapTargetFor(behavior, current, direction, viewport, maxOffset);
  if (behavior.disableIntervalMomentum || !std::isfinite(velocity) || velocity == 0 ||
      !std::isfinite(deceleration) || deceleration <= 0 || !std::isfinite(current)) {
    return next;
  }
  // Constant deceleration a stops a flick at v0 after v0^2 / 2a.
  const double travel = velocity * velocity / (2 * deceleration);
  const double stop = std::clamp(current + std::copysign(travel, velocity), 0.0, std::max(0.0, maxOffset));
  const double nearest = snapTargetFor(behavior, stop, 0, viewport, maxOffset);
  if (direction > 0) return std::max(nearest, next);
  if (direction < 0) return std::min(nearest, next);
  return nearest;
}

QtScrollSnap::QtScrollSnap(QQuickItem* flickable)
    : QObject(flickable), flickable_(flickable) {
  animation_.setTargetObject(flickable);
  animation_.setDuration(kSnapDurationMs);
  animation_.setEasingCurve(QEasingCurve::OutCubic);
  QObject::connect(flickable, SIGNAL(dragStarted()), this, SLOT(onDragStarted()));
  QObject::connect(flickable, SIGNAL(flickStarted()), this, SLOT(onFlickStarted()));
  QObject::connect(flickable, SIGNAL(movementEnded()), this, SLOT(onMovementEnded()));
}

void QtScrollSnap::apply(const ScrollBehavior& behavior) {
  behavior_ = behavior;
  if (flickable_.isNull()) return;
  flickable_->setProperty("interactive", behavior.scrollEnabled);
  flickable_->setProperty("flickableDirection", behavior.horizontal ? kHorizontalFlick : kVerticalFlick);
  flickable_->setProperty("flickDeceleration", flickDecelerationFor(behavior.decelerationRate));
  animation_.setPropertyName(behavior.horizontal ? "contentX" : "contentY");
}

double QtScrollSnap::offset() const {
  return flickable_->property(behavior_.horizontal ? "contentX" : "contentY").toDouble();
}

double QtScrollSnap::viewport() const {
  return behavior_.horizontal ? flickable_->width() : flickable_->height();
}

double QtScrollSnap::maxOffset() const {
  const double content = flickable_->property(behavior_.horizontal ? "contentWidth" : "contentHeight").toDouble();
  return std::max(0.0, content - viewport());
}

void QtScrollSnap::onDragStarted() {
  if (flickable_.isNull()) return;
  animation_.stop();
  dragStartOffset_ = offset();
}

void QtScrollSnap::onFlickStarted() {
  if (flickable_.isNull() || !behavior_.snaps()) return;
  const double moved = offset() - dragStartOffset_;
  const int direction = moved > kEpsilon ? 1 : moved < -kEpsilon ? -1 : 0;
  const double velocity =
      flickable_->property(behavior_.horizontal ? "horizontalVelocity" : "verticalVelocity").toDouble();
  const double deceleration = flickable_->property("flickDeceleration").toDouble();
  const double current = offset();
#if RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM
  const double target =
      flickSnapTargetFor(behavior_, current, velocity, deceleration, direction, viewport(), maxOffset());
#else
  // Projected momentum is opt-in until a device run proves it; by default a
  // flick stops at the next snap point, as disableIntervalMomentum does.
  (void)velocity;
  (void)deceleration;
  const double target = snapTargetFor(behavior_, current, direction, viewport(), maxOffset());
#endif
  // Stop Flickable's own momentum, then ease to the snap point instead. Queued
  // so the flick that is starting has finished setting itself up first.
  QMetaObject::invokeMethod(
      this,
      [this, target]() {
        if (flickable_.isNull()) return;
        QMetaObject::invokeMethod(flickable_.data(), "cancelFlick");
        animateTo(target);
      },
      Qt::QueuedConnection);
}

void QtScrollSnap::onMovementEnded() {
  if (flickable_.isNull() || !behavior_.snaps()) return;
  if (animation_.state() == QAbstractAnimation::Running) return;
  snapTo(0);
}

void QtScrollSnap::snapTo(int direction) {
  animateTo(snapTargetFor(behavior_, offset(), direction, viewport(), maxOffset()));
}

void QtScrollSnap::animateTo(double target) {
  const double current = offset();
  if (std::abs(target - current) <= kEpsilon) return;
  animation_.stop();
  animation_.setStartValue(current);
  animation_.setEndValue(target);
  animation_.start();
}

}  // namespace rnqnx::fabric
