// SPDX-License-Identifier: MIT
#pragma once

#include "SettingsJson.h"

#include <MarathonSettings/ScanState.hpp>

namespace rnqnx::embedhost {

/// The "scan" member of a Wi-Fi or Bluetooth snapshot.
margelo::nitro::marathon::ScanState scanState(const SettingsJson& snapshot);

}  // namespace rnqnx::embedhost
