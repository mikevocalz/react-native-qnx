// SPDX-License-Identifier: MIT
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <functional>

namespace rnqnx::fabric {

/// Rate-limits a ScrollView's `onScroll` to its `scrollEventThrottle`.
///
/// A Flickable notifies on every `contentX` and `contentY` change, which can be
/// several times per frame. With an interval of N ms, the first change emits at
/// once and later changes inside the interval are coalesced into one trailing
/// emission when the interval runs out, carrying the offset at that time.
/// `flush()` emits a pending change right away; the adapter calls it when a
/// drag, flick or movement ends, so the final offset always reaches JavaScript
/// before the end event. An interval of 0 or less emits every change, which is
/// what React Native's new architecture does for the default.
///
/// Parented to the Flickable, so it and its timer die with the item.
class QtScrollEventThrottle final : public QObject {
  Q_OBJECT

 public:
  QtScrollEventThrottle(std::function<void()> emitScroll, QObject* parent);

  void setIntervalMs(double intervalMs);
  double intervalMs() const { return intervalMs_; }

 public Q_SLOTS:
  /// The scroll offset changed.
  void notify();
  /// Emit a coalesced change now, if one is waiting.
  void flush();

 private:
  void emitNow();

  std::function<void()> emitScroll_;
  double intervalMs_{0};
  QElapsedTimer clock_;
  qint64 lastEmitMs_{-1};
  bool pending_{false};
  QTimer trailing_;
};

}  // namespace rnqnx::fabric
