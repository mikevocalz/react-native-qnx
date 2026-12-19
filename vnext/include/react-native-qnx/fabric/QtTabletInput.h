#pragma once

#include <QPointingDevice>
#include <QTabletEvent>
#if !QT_CONFIG(tabletevent)
#error "RNQNX_ENABLE_TABLET_INPUT requires a Qt build with tablet events"
#endif

#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

namespace rnqnx::fabric {

// One captured stylus per window. Hardware device identifiers never cross
// the JS boundary. Clear ownership before callbacks can re-enter the host.
struct TabletSample {
  std::int32_t tag;
  double x, y;
  std::uint64_t timestampMs;
  int buttons;
  std::optional<double> pressure, tiltX, tiltY;

  static TabletSample fromEvent(std::int32_t tag, const QPointF& position, const QTabletEvent& pen) {
    using Capability = QInputDevice::Capability;
    const auto caps = pen.pointingDevice()->capabilities();
    return {tag, position.x(), position.y(), pen.timestamp(), static_cast<int>(pen.buttons()),
            axis(caps.testFlag(Capability::Pressure), pen.pressure(), 0, 1),
            axis(caps.testFlag(Capability::XTilt), pen.xTilt(), -90, 90),
            axis(caps.testFlag(Capability::YTilt), pen.yTilt(), -90, 90)};
  }

  static std::optional<double> axis(bool supported, double value, double min, double max) {
    if (!supported || !std::isfinite(value) || value < min || value > max) return {};
    return value;
  }
};

struct TabletTracking {
  std::optional<TabletSample> contact, hover;

  template <class Emit>
  void leave(Emit deliver) {
    if (auto old = std::exchange(hover, std::nullopt)) deliver("hover-exit", *old);
  }

  template <class Emit>
  void cancel(Emit deliver) {
    if (auto old = std::exchange(contact, std::nullopt)) deliver("cancel", *old);
    leave(deliver);
  }

  template <class Emit>
  void updateHover(const TabletSample& sample, Emit deliver) {
    if (contact) return;
    if (hover && hover->tag != sample.tag) leave(deliver);
    hover = sample;
    deliver("hover", sample);
  }

  template <class Emit>
  void begin(const TabletSample& sample, Emit deliver) {
    cancel(deliver);
    contact = sample;
    deliver("down", sample);
  }

  template <class Emit>
  void update(const TabletSample& sample, bool release, Emit deliver) {
    if (!contact || contact->tag != sample.tag) return;
    if (release) contact.reset();
    else contact = sample;
    deliver(release ? "up" : "move", sample);
  }
};

}  // namespace rnqnx::fabric
