#include "../webgpu/QnxPlatformContext.h"
#include "Install.h"
#include <QThreadPool>
#include <RNWebGPUManager.h>

namespace rnqnx::gpu {
namespace {
struct WebGpuSession {
  QThreadPool decode;
  rnwgpu::RNWebGPUManager manager;
  WebGpuSession(facebook::jsi::Runtime &rt, Invoker js)
      : manager(&rt, std::move(js), makeQtPlatformContext(decode)) {
    decode.setMaxThreadCount(2);
  }
  ~WebGpuSession() { decode.waitForDone(); }
};
} // namespace
Manager startWebGPU(facebook::jsi::Runtime &rt, Invoker js) {
  return std::make_shared<WebGpuSession>(rt, std::move(js));
}
} // namespace rnqnx::gpu
