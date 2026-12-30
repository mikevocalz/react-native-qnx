// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <NitroModules/Callback.hpp>

#include <cstdint>
#include <memory>

namespace rnqnx::embedhost {

/// The `{remove}` a listener method returns, for the listener or close action
/// registered as `id`. Removing twice, or after the app is unmounted, does
/// nothing. `Subscription` is the package's generated ListenerSubscription.
template <typename Subscription>
Subscription makeSubscription(const std::shared_ptr<RootHostServices>& services, std::uint64_t id) {
  return Subscription(margelo::nitro::Callback<void()>::make(
      [weak = std::weak_ptr<RootHostServices>(services), id] {
        if (const auto owner = weak.lock()) owner->remove(id);
      }));
}

}  // namespace rnqnx::embedhost
