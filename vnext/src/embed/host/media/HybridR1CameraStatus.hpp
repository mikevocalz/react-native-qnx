// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonMedia/HybridR1CameraStatusSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.R1CameraStatus: what the host's camera() reports, in the apps'
/// terms.
class HybridR1CameraStatus final : public HybridR1CameraStatusSpec {
 public:
  HybridR1CameraStatus();

  bool getIsR1() override;
  R1CameraStatusSnapshot getSnapshot() override;
  ListenerSubscription addOnChangedListener(
      const Callback<void(const R1CameraStatusSnapshot& /* snapshot */)>& onChanged) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
