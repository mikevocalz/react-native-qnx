#include "../skia/QtSkiaContext.h"
#include "Install.h"
#include <RNSkManager.h>

namespace rnqnx::gpu {
namespace {
struct SkiaSession {
  std::shared_ptr<RNSkia::RNSkPlatformContext> context;
  RNSkia::RNSkManager manager;
  SkiaSession(facebook::jsi::Runtime &rt, Invoker js, float density)
      : context(
            makeQtSkiaContext(js, density, {"qrc:/rnqnx-skia/default.ttf"})),
        manager(&rt, std::move(js), context) {}
  ~SkiaSession() { closeQtSkiaContext(context); }
};
} // namespace
Manager startSkia(facebook::jsi::Runtime &rt, Invoker js, float density) {
  return std::make_shared<SkiaSession>(rt, std::move(js), density);
}
} // namespace rnqnx::gpu
