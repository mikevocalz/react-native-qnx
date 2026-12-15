#pragma once

namespace rnqnx::gpu {
enum class Verdict {
  Pending,
  WrongBackend,
  MissingDevice,
  Software,
  OldApi,
  Ready
};

constexpr Verdict classify(bool vulkan, bool handles, bool cpu, unsigned major,
                           unsigned minor) {
  if (!vulkan)
    return Verdict::WrongBackend;
  if (!handles)
    return Verdict::MissingDevice;
  if (cpu)
    return Verdict::Software;
  if (major < 1 || (major == 1 && minor < 1))
    return Verdict::OldApi;
  return Verdict::Ready;
}

constexpr bool passed(Verdict result, bool swapped) {
  return result == Verdict::Ready && swapped;
}
} // namespace rnqnx::gpu
