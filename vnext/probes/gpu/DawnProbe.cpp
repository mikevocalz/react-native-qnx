#include <dawn/dawn_proc.h>
#include <dawn/native/DawnNative.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>

namespace {
constexpr std::uint32_t kGreen = 0xff00ff00u;

// Read back an actual dispatch. Enumeration alone does not exercise Tint's
// WGSL-to-SPIR-V path, queue submission, or device-to-host transfers.
bool dispatchGreen(const wgpu::Instance &instance, const wgpu::Device &device) {
  wgpu::ShaderSourceWGSL source{};
  source.code = R"(
    @group(0) @binding(0) var<storage, read_write> pixel: u32;
    @compute @workgroup_size(1) fn main() {
      pixel = pack4x8unorm(vec4f(0.0, 1.0, 0.0, 1.0));
    }
  )";
  wgpu::ShaderModuleDescriptor shader{};
  shader.nextInChain = &source;
  wgpu::ComputePipelineDescriptor descriptor{};
  descriptor.compute.module = device.CreateShaderModule(&shader);
  descriptor.compute.entryPoint = "main";
  const auto pipeline = device.CreateComputePipeline(&descriptor);

  wgpu::BufferDescriptor buffer{};
  buffer.size = sizeof(kGreen);
  buffer.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc;
  const auto output = device.CreateBuffer(&buffer);
  buffer.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
  const auto staging = device.CreateBuffer(&buffer);

  wgpu::BindGroupEntry entry{};
  entry.binding = 0;
  entry.buffer = output;
  entry.size = buffer.size;
  wgpu::BindGroupDescriptor group{};
  group.layout = pipeline.GetBindGroupLayout(0);
  group.entryCount = 1;
  group.entries = &entry;
  const auto encoder = device.CreateCommandEncoder();
  const auto pass = encoder.BeginComputePass();
  pass.SetPipeline(pipeline);
  pass.SetBindGroup(0, device.CreateBindGroup(&group));
  pass.DispatchWorkgroups(1);
  pass.End();
  encoder.CopyBufferToBuffer(output, 0, staging, 0, buffer.size);
  const auto commands = encoder.Finish();
  device.GetQueue().Submit(1, &commands);

  // Poll the future without requiring the optional TimedWaitAny feature.
  // A late cancellation callback must never reference a dead stack frame.
  const auto future = staging.MapAsync(
      wgpu::MapMode::Read, 0, buffer.size, wgpu::CallbackMode::WaitAnyOnly,
      [](wgpu::MapAsyncStatus, wgpu::StringView) {});
  const auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(5);
  for (;;) {
    const auto status = instance.WaitAny(future, 0);
    if (status == wgpu::WaitStatus::Success)
      break;
    if (status != wgpu::WaitStatus::TimedOut ||
        std::chrono::steady_clock::now() >= deadline) {
      std::fputs("Dawn map wait failed or timed out\n", stderr);
      return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if (staging.GetMapState() != wgpu::BufferMapState::Mapped)
    return false;
  const auto *mapped = staging.GetConstMappedRange(0, buffer.size);
  std::uint32_t pixel = 0;
  if (mapped)
    std::memcpy(&pixel, mapped, sizeof(pixel));
  staging.Unmap();
  return pixel == kGreen;
}
} // namespace

// Separate process: never replace the application's global Dawn dispatch table.
int main() {
  dawnProcSetProcs(&dawn::native::GetProcs());
  dawn::native::Instance instance;
  const wgpu::Instance api(instance.Get());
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
    if (!dispatchGreen(api, device)) {
      std::fputs("Dawn WGSL compute or readback failed\n", stderr);
      continue;
    }
    std::printf("{\"backend\":\"Vulkan\",\"vendorId\":%u,\"deviceId\":%u,"
                "\"packedGreen\":%u,\"externalImages\":%s,"
                "\"maxComputeInvocations\":%u}\n",
                info.vendorID, info.deviceID, kGreen,
                candidate.SupportsExternalImages() ? "true" : "false",
                limits.maxComputeInvocationsPerWorkgroup);
    return 0;
  }
  std::fputs("No Dawn Vulkan adapter passed the hardware compute check\n",
             stderr);
  return 1;
}
