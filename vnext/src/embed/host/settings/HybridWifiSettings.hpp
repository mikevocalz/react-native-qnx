// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonSettings/HybridWifiSettingsSpec.hpp>

#include <memory>
#include <string>

namespace margelo::nitro::marathon {

/// marathon.WifiSettings: the host's Wi-Fi scan and join.
class HybridWifiSettings final : public HybridWifiSettingsSpec {
 public:
  HybridWifiSettings();

  WifiSnapshot getSnapshot() override;
  void startScan() override;
  void releaseScan() override;
  void join(double networkId, const std::string& passphrase) override;
  void cancelJoin() override;
  SettingsSubscription addOnChangedListener(
      const Callback<void(const WifiSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
