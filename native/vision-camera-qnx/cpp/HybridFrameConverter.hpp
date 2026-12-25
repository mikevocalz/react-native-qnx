#pragma once

#include <VisionCamera/HybridFrameConverterSpec.hpp>

namespace margelo::nitro::camera {

// Frames and depth maps exist only inside frame processors, which QNX does not
// run, so every conversion fails with `camera/frame-processors-unsupported`.
class HybridFrameConverter final : public HybridFrameConverterSpec {
 public:
  HybridFrameConverter() = default;

  adapters::NitroImage::HybridImageSpecCxx convertFrameToImage(
      const std::shared_ptr<HybridFrameSpec>& frame) override;
  Promise<adapters::NitroImage::HybridImageSpecCxx> convertFrameToImageAsync(
      const std::shared_ptr<HybridFrameSpec>& frame) override;
  adapters::NitroImage::HybridImageSpecCxx convertDepthToImage(
      const std::shared_ptr<HybridDepthSpec>& depth) override;
  Promise<adapters::NitroImage::HybridImageSpecCxx> convertDepthToImageAsync(
      const std::shared_ptr<HybridDepthSpec>& depth) override;
};

} // namespace margelo::nitro::camera
