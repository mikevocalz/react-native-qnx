#include "QnxPlatformContext.h"

#include <atomic>
#include <cmath>
#include <stdexcept>

namespace rnqnx::gpu {
namespace {
using namespace rnwgpu;
using Success = std::function<void(ImageData)>;
using Failure = std::function<void(std::string)>;
constexpr size_t maxBytes = 16 * 1024 * 1024;

[[noreturn]] void unsupported(const char *operation) {
  throw std::runtime_error(std::string("QNX WebGPU unsupported: ") + operation);
}

void validateSize(size_t length) {
  if (!length || length > maxBytes)
    throw std::invalid_argument("Invalid encoded image size");
}

ImageData decodeBlob(const PlatformServices &services, const std::string &id,
                     double offset, double size) {
  if (!services.readBlob)
    unsupported("blob store");
  if (id.empty() || id.size() > 1024 || !std::isfinite(offset) ||
      !std::isfinite(size) || offset < 0 || size < 1 || size > maxBytes ||
      offset + size > UINT32_MAX || std::trunc(offset) != offset ||
      std::trunc(size) != size)
    throw std::invalid_argument("Invalid blob range");
  const auto length = static_cast<size_t>(size);
  const auto bytes = services.readBlob(id, static_cast<size_t>(offset), length);
  if (bytes.size() != length)
    throw std::runtime_error("Incomplete blob read");
  return services.decode(bytes);
}

class Context final : public PlatformContext {
  PlatformServices services;
  // Credits include running and queued tasks. Keep the CPU input copies
  // bounded.
  std::shared_ptr<std::atomic<unsigned>> pending =
      std::make_shared<std::atomic<unsigned>>(0);

  template <class MakeTask>
  void submit(MakeTask makeTask, Success success, Failure failure) {
    if (pending->fetch_add(1) >= 2) {
      pending->fetch_sub(1);
      return failure("QNX image queue full");
    }
    std::string reason = "QNX image worker unavailable";
    try {
      auto work = [task = makeTask(), count = pending,
                   success = std::move(success), failure]() mutable {
        ImageData image{};
        try {
          image = task();
        } catch (const std::exception &e) {
          count->fetch_sub(1);
          return failure(e.what());
        } catch (...) {
          count->fetch_sub(1);
          return failure("Image decode failed");
        }
        count->fetch_sub(1);
        success(std::move(image));
      };
      if (services.enqueue(std::move(work)))
        return;
    } catch (const std::exception &e) {
      reason = e.what();
    }
    pending->fetch_sub(1);
    failure(reason);
  }

public:
  explicit Context(PlatformServices deps) : services(std::move(deps)) {
    if (!services.enqueue || !services.decode)
      throw std::invalid_argument("Decoder and worker queue are required");
  }

  ImageData createImageBitmapFromData(std::span<const uint8_t> data) override {
    validateSize(data.size());
    return services.decode(data);
  }
  void createImageBitmapFromDataAsync(std::span<const uint8_t> data, Success ok,
                                      Failure error) override {
    submit(
        [&] {
          validateSize(data.size());
          return [decode = services.decode,
                  owned = PlatformServices::Bytes(data.begin(), data.end())] {
            return decode(owned);
          };
        },
        std::move(ok), std::move(error));
  }
  ImageData createImageBitmap(std::string id, double offset,
                              double size) override {
    return decodeBlob(services, id, offset, size);
  }
  void createImageBitmapAsync(std::string id, double offset, double size,
                              Success ok, Failure error) override {
    submit(
        [&] {
          return [deps = services, id = std::move(id), offset, size] {
            return decodeBlob(deps, id, offset, size);
          };
        },
        std::move(ok), std::move(error));
  }

  std::function<void(void *)> retainNativeWindow(void *window) override {
    if (!window || !services.leaseWindow)
      unsupported("unregistered native window");
    auto lease = services.leaseWindow(window);
    if (!lease || lease.get() != window)
      unsupported("foreign native window");
    struct Slot {
      std::once_flag flag;
      std::shared_ptr<void> token;
    };
    auto slot = std::make_shared<Slot>();
    slot->token = std::move(lease);
    return [slot](void *) {
      std::call_once(slot->flag, [&] { slot->token.reset(); });
    };
  }

  void snapshotView(const ViewSnapshotRequest &, Success,
                    std::function<void(VideoFrameHandle)>,
                    Failure error) override {
    error("QNX WebGPU unsupported: view snapshots");
  }
  VideoFrameHandle loadVideoFrame(const std::string &) override {
    unsupported("video decode");
  }
  VideoFrameHandle createTestVideoFrame(uint32_t, uint32_t,
                                        VideoPixelFormat) override {
    unsupported("video frame");
  }
  VideoFrameHandle createNativeBuffer(uint32_t, uint32_t, wgpu::TextureFormat,
                                      bool) override {
    unsupported("native buffer");
  }
  std::unique_ptr<IVideoPlayer>
  createTestVideoPlayer(const std::string &, VideoPixelFormat) override {
    unsupported("video playback");
  }
  VideoFrameHandle wrapNativeBuffer(void *) override {
    unsupported("foreign buffer");
  }
  std::string writeTestVideoFile() override { unsupported("test video"); }
};
} // namespace

std::shared_ptr<rnwgpu::PlatformContext>
makePlatformContext(PlatformServices services) {
  return std::make_shared<Context>(std::move(services));
}
} // namespace rnqnx::gpu
