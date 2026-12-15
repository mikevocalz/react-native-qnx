#include <dawn/dawn_proc.h>
#include <dawn/native/DawnNative.h>

#include <cstdio>

// Separate process: never replace the application's global Dawn dispatch table.
int main() {
  dawnProcSetProcs(&dawn::native::GetProcs());
  dawn::native::Instance instance;
  wgpu::RequestAdapterOptions options{};
  options.backendType = wgpu::BackendType::Vulkan;
  for (auto &candidate : instance.EnumerateAdapters(&options)) {
    wgpu::Adapter adapter(candidate.Get());
    wgpu::AdapterInfo info{};
    if (adapter.GetInfo(&info) != wgpu::Status::Success ||
        info.backendType != wgpu::BackendType::Vulkan ||
        info.adapterType == wgpu::AdapterType::CPU) {
      continue;
    }
    auto device = wgpu::Device::Acquire(candidate.CreateDevice());
    if (!device)
      continue;
    wgpu::Limits limits{};
    if (device.GetLimits(&limits) != wgpu::Status::Success ||
        limits.maxComputeInvocationsPerWorkgroup == 0 ||
        limits.maxStorageBuffersPerShaderStage == 0 ||
        limits.maxTextureDimension2D < 16) {
      continue;
    }
    std::printf("{\"backend\":\"Vulkan\",\"vendorId\":%u,\"deviceId\":%u,"
                "\"externalImages\":%s,\"maxComputeInvocations\":%u}\n",
                info.vendorID, info.deviceID,
                candidate.SupportsExternalImages() ? "true" : "false",
                limits.maxComputeInvocationsPerWorkgroup);
    return 0;
  }
  std::fputs("No usable Dawn Vulkan adapter and device for compute\n", stderr);
  return 1;
}
