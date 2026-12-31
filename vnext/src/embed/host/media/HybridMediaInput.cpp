// SPDX-License-Identifier: MIT
#include "HybridMediaInput.hpp"

#include "HostSubscription.h"
#include "HostTable.h"

#include <optional>

namespace margelo::nitro::marathon {
namespace {

std::optional<MediaCommand> command(std::uint32_t kind) {
  switch (kind) {
    case RNQNX_INPUT_ACTION:
      return MediaCommand::ACTION;
    case RNQNX_INPUT_ACTION_LONG:
      return MediaCommand::ACTION_LONG;
    case RNQNX_INPUT_FOCUS:
      return MediaCommand::FOCUS;
    case RNQNX_INPUT_SHUTTER:
      return MediaCommand::SHUTTER;
    default:
      return std::nullopt;
  }
}

}  // namespace

HybridMediaInput::HybridMediaInput() : services_(rnqnx::embedhost::RootHostServices::current()) {}

bool HybridMediaInput::getHasWheel() {
  return rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_WHEEL);
}

bool HybridMediaInput::getHasShutterButton() {
  return rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_SHUTTER_BUTTON);
}

ListenerSubscription HybridMediaInput::addOnWheelListener(const Callback<void(double /* steps */)>& onWheel) {
  const auto id = services_->addInputSink([onWheel](std::uint32_t kind, std::int32_t value) {
    if (kind != RNQNX_INPUT_WHEEL) return false;
    // Called now, not queued: the host is told whether the app took the
    // control when rnqnx_embed_input() returns.
    onWheel.callSync(static_cast<double>(value));
    return true;
  });
  return rnqnx::embedhost::makeSubscription<ListenerSubscription>(services_, id);
}

ListenerSubscription HybridMediaInput::addOnCommandListener(
    const Callback<void(MediaCommand /* command */)>& onCommand) {
  const auto id = services_->addInputSink([onCommand](std::uint32_t kind, std::int32_t) {
    const auto named = command(kind);
    if (!named) return false;
    onCommand.callSync(*named);
    return true;
  });
  return rnqnx::embedhost::makeSubscription<ListenerSubscription>(services_, id);
}

}  // namespace margelo::nitro::marathon
