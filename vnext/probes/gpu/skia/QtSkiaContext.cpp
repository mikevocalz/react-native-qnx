#include "QtSkiaContext.h"
#include "QtResources.h"
#include <cmath>
#include <include/ports/SkFontMgr_data.h>
#include <rnskia/RNDawnContext.h>
#include <rnskia/RNSkPlatformContext.h>

namespace rnqnx::gpu {
namespace {
class Context final : public RNSkia::RNSkPlatformContext {
  Dispatch dispatch;
  sk_sp<SkFontMgr> fonts;

public:
  Context(std::shared_ptr<facebook::react::CallInvoker> invoker, float density,
          const std::vector<std::string> &resources)
      : RNSkPlatformContext(std::move(invoker), density) {
    if (resources.empty() || resources.size() > 16)
      throw std::invalid_argument("Supply 1 to 16 bundled font resources");
    std::vector<sk_sp<SkData>> data;
    for (const auto &uri : resources) {
      const auto bytes = resourceBytes(uri);
      if (bytes.isEmpty())
        throw std::invalid_argument("Cannot load bundled Skia font");
      data.push_back(SkData::MakeWithCopy(bytes.constData(), bytes.size()));
    }
    fonts = SkFontMgr_New_Custom_Data(data);
    if (!fonts || fonts->countFamilies() == 0)
      throw std::runtime_error("Invalid Skia fonts");
  }

  void runOnMainThread(std::function<void()> task) override {
    dispatch.post(std::move(task));
  }
  void performStreamOperation(
      const std::string &uri,
      const std::function<void(std::unique_ptr<SkStreamAsset>)> &op) override {
    if (!op)
      throw std::invalid_argument("Missing Skia stream callback");
    dispatch.load(uri, [op](QByteArray bytes) {
      std::unique_ptr<SkStreamAsset> stream;
      if (!bytes.isEmpty()) {
        try {
          stream = SkMemoryStream::MakeCopy(bytes.constData(), bytes.size());
        } catch (...) {
          qCritical("Skia stream allocation failed");
        }
      }
      op(std::move(stream));
    });
  }
  void raiseError(const std::exception &error) override {
    throw std::runtime_error(error.what());
  }
  sk_sp<SkSurface> makeOffscreenSurface(int width, int height,
                                        bool p3) override {
    if (width <= 0 || height <= 0)
      throw std::invalid_argument("Invalid Skia dimensions");
    auto &dawn = RNSkia::DawnContext::getInstance();
    const auto limit = dawn.getMaxTextureDimension();
    if (static_cast<unsigned>(width) > limit ||
        static_cast<unsigned>(height) > limit)
      throw std::runtime_error(
          "Skia device unavailable or surface exceeds GPU limits");
    return dawn.MakeOffscreen(width, height, p3);
  }
  sk_sp<SkFontMgr> createFontMgr() override { return fonts; }
  void close() { dispatch.close(); }
};
} // namespace

std::shared_ptr<RNSkia::RNSkPlatformContext>
makeQtSkiaContext(std::shared_ptr<facebook::react::CallInvoker> invoker,
                  float density, std::vector<std::string> fontResources) {
  if (!invoker || !std::isfinite(density) || density <= 0)
    throw std::invalid_argument("Invalid Skia invoker or pixel density");
  return std::make_shared<Context>(std::move(invoker), density, fontResources);
}

void closeQtSkiaContext(
    const std::shared_ptr<RNSkia::RNSkPlatformContext> &context) {
  auto owner = std::dynamic_pointer_cast<Context>(context);
  if (!owner)
    throw std::invalid_argument("Expected Qt Skia context");
  owner->close();
}
} // namespace rnqnx::gpu
