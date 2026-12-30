// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonSettings/HybridBluetoothSettingsSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.BluetoothSettings: the host's Bluetooth scan.
class HybridBluetoothSettings final : public HybridBluetoothSettingsSpec {
 public:
  HybridBluetoothSettings();

  BluetoothSnapshot getSnapshot() override;
  void startScan() override;
  void releaseScan() override;
  SettingsSubscription addOnChangedListener(
      const Callback<void(const BluetoothSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
