#include "HybridFrameConverter.hpp"

#include "VisionCameraQnxErrors.hpp"

namespace margelo::nitro::camera {

using adapters::NitroImage::HybridImageSpecCxx;
using qnx::frameProcessorsUnsupported;

HybridImageSpecCxx HybridFrameConverter::convertFrameToImage(const std::shared_ptr<HybridFrameSpec>&) {
  throw frameProcessorsUnsupported("convertFrameToImage");
}
Promise<HybridImageSpecCxx> HybridFrameConverter::convertFrameToImageAsync(
    const std::shared_ptr<HybridFrameSpec>&) {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(frameProcessorsUnsupported("convertFrameToImageAsync")));
}
HybridImageSpecCxx HybridFrameConverter::convertDepthToImage(const std::shared_ptr<HybridDepthSpec>&) {
  throw frameProcessorsUnsupported("convertDepthToImage");
}
Promise<HybridImageSpecCxx> HybridFrameConverter::convertDepthToImageAsync(
    const std::shared_ptr<HybridDepthSpec>&) {
  return Promise<HybridImageSpecCxx>::rejected(std::make_exception_ptr(frameProcessorsUnsupported("convertDepthToImageAsync")));
}

} // namespace margelo::nitro::camera
