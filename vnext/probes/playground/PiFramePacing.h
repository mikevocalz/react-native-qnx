#pragma once

#include <QQuickWindow>

#if defined(Q_OS_QNX)
#include <QGuiApplication>
#include <QThread>

#include <chrono>
#include <thread>
#endif

namespace rnqnx::playground {

// Opt in only on the Pi 400 image where blocking swaps take about 200 ms.
// A zero swap interval alone lets Qt redraw as fast as the GPU allows.
// Space render starts even after a missed frame, without delaying the GUI.
inline void configurePiFramePacing([[maybe_unused]] QQuickWindow& window) {
#if defined(Q_OS_QNX)
  if (qgetenv("RNQNX_PI_FRAME_PACING") != "1" ||
      QGuiApplication::platformName() != QStringLiteral("qnx") ||
      qgetenv("QSG_RENDER_LOOP") == "basic" || qgetenv("QT_QUICK_BACKEND") == "software")
    return;

  auto format = window.format();
  format.setSwapInterval(0);
  window.setFormat(format);
  using Clock = std::chrono::steady_clock;
  QObject::connect(
      &window, &QQuickWindow::beforeRendering, &window,
      [gui = window.thread(), next = Clock::time_point{}]() mutable {
        if (QThread::currentThread() == gui) return;
        if (const auto now = Clock::now(); now < next) std::this_thread::sleep_until(next);
        next = Clock::now() + std::chrono::microseconds(16667);
      },
      Qt::DirectConnection);
#endif
}

}  // namespace rnqnx::playground
