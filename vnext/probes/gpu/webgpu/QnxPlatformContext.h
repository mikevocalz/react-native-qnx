#pragma once
#include <rnwgpu/PlatformContext.h>

namespace rnqnx::gpu {

struct PlatformServices {
  using Bytes = std::vector<uint8_t>;
  // The queue drains accepted work before the RN call invoker is retired.
  // On rejection it must not retain or dispatch the callback.
  std::function<bool(std::function<void()>)> enqueue;
  std::function<rnwgpu::ImageData(std::span<const uint8_t>)> decode;
  // Optional app-scoped blob lookup. Never interpret a blob ID as a path.
  std::function<Bytes(const std::string &, size_t, size_t)> readBlob;
  // Host lookup only. Return a thread-safe lease on a registered window.
  // The lease's final deleter must schedule Qt destruction on its owner.
  std::function<std::shared_ptr<void>(void *)> leaseWindow;
};

std::shared_ptr<rnwgpu::PlatformContext>
makePlatformContext(PlatformServices services);

} // namespace rnqnx::gpu

#if defined(RNQNX_WEBGPU_QT)
#include <QtCore/qglobal.h>
QT_BEGIN_NAMESPACE
class QThreadPool;
QT_END_NAMESPACE

namespace rnqnx::gpu {
// Drain the caller-owned pool before retiring the JS completion queue.
std::shared_ptr<rnwgpu::PlatformContext>
makeQtPlatformContext(QThreadPool &pool);
} // namespace rnqnx::gpu
#endif
