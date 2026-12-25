// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtScrollEventThrottle.h"

#include <cmath>
#include <utility>

namespace rnqnx::fabric {

QtScrollEventThrottle::QtScrollEventThrottle(std::function<void()> emitScroll, QObject* parent)
    : QObject(parent), emitScroll_(std::move(emitScroll)) {
  clock_.start();
  trailing_.setSingleShot(true);
  QObject::connect(&trailing_, &QTimer::timeout, this, &QtScrollEventThrottle::flush);
}

void QtScrollEventThrottle::setIntervalMs(double intervalMs) {
  intervalMs_ = std::isfinite(intervalMs) && intervalMs > 0 ? intervalMs : 0;
  if (intervalMs_ == 0) flush();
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
  if (!trailing_.isActive()) {
    trailing_.start(static_cast<int>(interval - (now - lastEmitMs_)));
  }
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
