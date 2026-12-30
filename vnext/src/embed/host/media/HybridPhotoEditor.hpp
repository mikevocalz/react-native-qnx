// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonMedia/HybridPhotoEditorSpec.hpp>

#include <memory>
#include <string>

namespace margelo::nitro::marathon {

/// marathon.PhotoEditor: opens the host's photos for editing.
class HybridPhotoEditor final : public HybridPhotoEditorSpec {
 public:
  HybridPhotoEditor();

  Promise<std::shared_ptr<HybridEditSessionSpec>> openSession(const std::string& assetId) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
