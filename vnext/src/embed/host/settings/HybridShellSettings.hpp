// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonSettings/HybridShellSettingsSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.ShellSettings: the host shell's clock, backlight, volume, wheel
/// and lock settings, read and written through the host table.
class HybridShellSettings final : public HybridShellSettingsSpec {
 public:
  HybridShellSettings();

  ShellSettingsSnapshot getSnapshot() override;
  void update(const ShellSettingsPatch& patch) override;
  SettingsSubscription addOnChangedListener(
      const Callback<void(const ShellSettingsSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
