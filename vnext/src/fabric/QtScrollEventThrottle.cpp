// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtScrollEventThrottle.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace rnqnx::fabric {

QtScrollEventThrottle::QtScrollEventThrottle(std::function<void()> emitScroll, QObject* parent)
    : QObject(parent), emitScroll_(std::move(emitScroll)) {
  clock_.start();
  trailing_.setSingleShot(true);
  trailing_.setTimerType(Qt::PreciseTimer);
  QObject::connect(&trailing_, &QTimer::timeout, this, &QtScrollEventThrottle::flush);
}

void QtScrollEventThrottle::setIntervalMs(double intervalMs) {
  // QTimer::start(int) accepts at most INT_MAX milliseconds. Bound the
  // effective interval before converting an application-supplied double.
  const double bounded = std::isfinite(intervalMs) && intervalMs > 0
      ? std::min(intervalMs, static_cast<double>(std::numeric_limits<int>::max()))
      : 0;
  if (bounded == intervalMs_) return;
  intervalMs_ = bounded;
  if (pending_) {
    trailing_.stop();
    notify();
  }
}

void QtScrollEventThrottle::notify() {
  if (intervalMs_ <= 0) {
    emitNow();
    return;
  }
  const qint64 now = clock_.elapsed();
  const auto interval = static_cast<qint64>(std::ceil(intervalMs_));
  if (lastEmitMs_ < 0 || now - lastEmitMs_ >= interval) {
    emitNow();
    return;
  }
  pending_ = true;
  // RED-ONLY MUTATION: trailing timer disabled to prove the new test catches it.
  // if (!trailing_.isActive()) {
  //   trailing_.start(static_cast<int>(interval - (now - lastEmitMs_)));
  // }
}

void QtScrollEventThrottle::flush() {
  if (pending_) emitNow();
}

void QtScrollEventThrottle::emitNow() {
  pending_ = false;
  trailing_.stop();
  lastEmitMs_ = clock_.elapsed();
  if (emitScroll_) emitScroll_();
}

}  // namespace rnqnx::fabric
