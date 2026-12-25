#include "HybridNativeThreadFactory.hpp"

#include "VisionCameraQnxErrors.hpp"

namespace margelo::nitro::camera {

std::shared_ptr<HybridNativeThreadSpec> HybridNativeThreadFactory::createNativeThread(const std::string&) {
  throw qnx::frameProcessorsUnsupported("createNativeThread");
}

} // namespace margelo::nitro::camera
