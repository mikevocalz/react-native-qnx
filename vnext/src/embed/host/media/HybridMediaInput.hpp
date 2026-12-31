// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonMedia/HybridMediaInputSpec.hpp>

#include <memory>

namespace margelo::nitro::marathon {

/// marathon.MediaInput: the controls the host sends with rnqnx_embed_input().
class HybridMediaInput final : public HybridMediaInputSpec {
 public:
  HybridMediaInput();

  bool getHasWheel() override;
  bool getHasShutterButton() override;
  ListenerSubscription addOnWheelListener(const Callback<void(double /* steps */)>& onWheel) override;
  ListenerSubscription addOnCommandListener(
      const Callback<void(MediaCommand /* command */)>& onCommand) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
