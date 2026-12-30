// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonSettings/HybridCellularStatusSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.CellularStatus: what the host reports about its modem.
class HybridCellularStatus final : public HybridCellularStatusSpec {
 public:
  HybridCellularStatus();

  CellularSnapshot getSnapshot() override;
  SettingsSubscription addOnChangedListener(
      const Callback<void(const CellularSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
