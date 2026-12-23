#pragma once

#include <memory>
#include <string>
#include <vector>

namespace facebook::react {
class CallInvoker;
}
namespace RNSkia {
class RNSkPlatformContext;
}

namespace rnqnx::gpu {
// Both operations run on the application thread. Stop new producers before
// draining, then destroy the Skia manager before releasing the JS runtime.
std::shared_ptr<RNSkia::RNSkPlatformContext>
makeQtSkiaContext(std::shared_ptr<facebook::react::CallInvoker> invoker,
                  float density, std::vector<std::string> fontResources);

void closeQtSkiaContext(
    const std::shared_ptr<RNSkia::RNSkPlatformContext> &context);
} // namespace rnqnx::gpu
