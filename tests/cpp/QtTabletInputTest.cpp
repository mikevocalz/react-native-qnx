#ifdef NDEBUG
#undef NDEBUG
#endif
#include "react-native-qnx/fabric/QtTabletInput.h"

#include <cassert>
#include <limits>
#include <string>
#include <vector>

using rnqnx::fabric::TabletSample;
using rnqnx::fabric::TabletTracking;

int main() {
  using Caps = QInputDevice::Capability;
  auto sample = [](QInputDevice::Capabilities caps, int tag) {
    QPointingDevice device(QStringLiteral("stylus"), 1, QInputDevice::DeviceType::Stylus,
                           QPointingDevice::PointerType::Pen, caps, 1, 2);
    QTabletEvent event(QEvent::TabletPress, &device, {100, 80}, {200, 160},
                       0.625, -21, 10, 0, 0, 0, Qt::NoModifier, Qt::LeftButton, Qt::LeftButton);
    event.setTimestamp(12345);
    return TabletSample::fromEvent(tag, {24.5, 30}, event);
  };
  const auto pen = sample(Caps::Position | Caps::Pressure | Caps::XTilt | Caps::YTilt, 7);
  assert(pen.x == 24.5 && pen.y == 30 && pen.timestampMs == 12345 && pen.buttons == 1);
  assert(pen.pressure == 0.625 && pen.tiltX == -21 && pen.tiltY == 10);
  const auto basic = sample(Caps::Position, 9);
  assert(!basic.pressure && !basic.tiltX && !basic.tiltY);
  assert(TabletSample::axis(true, 0, 0, 1) == 0);
  assert(!TabletSample::axis(true, 2, 0, 1));
  assert(!TabletSample::axis(true, std::numeric_limits<double>::quiet_NaN(), 0, 1));

  TabletTracking state;
  std::vector<std::string> calls;
  auto send = [&](const char* name, const TabletSample& input) {
    calls.emplace_back(name + std::to_string(input.tag));
  };
  state.updateHover(pen, send);
  state.updateHover(basic, send);
  state.begin(basic, send);
  state.update(pen, false, send);
  state.update(basic, false, send);
  state.cancel(send);
  state.cancel(send);
  state.update(basic, true, send);
  state.begin(pen, send);
  state.update(pen, true, send);
  assert((calls == std::vector<std::string>{"hover7", "hover-exit7", "hover9", "hover-exit9",
                                             "down9", "move9", "cancel9", "down7", "up7"}));
}
