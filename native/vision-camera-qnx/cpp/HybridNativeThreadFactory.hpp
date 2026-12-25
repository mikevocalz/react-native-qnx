#pragma once

#include <VisionCamera/HybridNativeThreadFactorySpec.hpp>

namespace margelo::nitro::camera {

// Frame processors need worklet threads, which the QNX host does not run for
// VisionCamera. Construction works; creating a thread fails with
// `camera/frame-processors-unsupported`.
class HybridNativeThreadFactory final : public HybridNativeThreadFactorySpec {
 public:
  HybridNativeThreadFactory() = default;

  std::shared_ptr<HybridNativeThreadSpec> createNativeThread(const std::string& name) override;
};

} // namespace margelo::nitro::camera
