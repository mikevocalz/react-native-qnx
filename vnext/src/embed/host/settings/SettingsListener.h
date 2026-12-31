// SPDX-License-Identifier: MIT
#pragma once

#include "HostSettings.h"
#include "HostSubscription.h"

#include <MarathonSettings/SettingsSubscription.hpp>
#include <NitroModules/Callback.hpp>

#include <QtGlobal>

#include <cstdint>
#include <exception>
#include <memory>

namespace rnqnx::embedhost {

/// Calls `onChanged` with what `read` returns each time the host reports
/// that `service` changed (RNQNX_HOST_EVENT_SETTINGS), until the returned
/// subscription is removed or the app is unmounted. A change whose snapshot
/// cannot be read is logged and not delivered.
template <typename Snapshot, typename Read>
margelo::nitro::marathon::SettingsSubscription listenToSettings(
    const std::shared_ptr<RootHostServices>& services, const SettingsService& service,
    const margelo::nitro::Callback<void(const Snapshot&)>& onChanged, Read read) {
  const auto id = services->addEventSink(
      [onChanged, read, service](std::uint32_t kind, std::int64_t changed, std::int64_t) {
        if (kind != RNQNX_HOST_EVENT_SETTINGS || changed != static_cast<std::int64_t>(service.id)) return;
        try {
          onChanged.callAndForget(read());
        } catch (const std::exception& error) {
          qWarning("rnqnx embed: a settings change was not delivered: %s", error.what());
        }
      });
  return makeSubscription<margelo::nitro::marathon::SettingsSubscription>(services, id);
}

}  // namespace rnqnx::embedhost
