#pragma once

namespace rnqnx::gpu {
enum class Verdict {
  Pending,
  WrongBackend,
  MissingDevice,
  Software,
  OldApi,
  Ready,
  MissingQueue,
  SceneGraphError,
  Timeout,
  WrongPlatform
};

constexpr const char *name(Verdict verdict) {
  switch (verdict) {
  case Verdict::Pending:
    return "pending";
  case Verdict::WrongBackend:
    return "wrong-backend";
  case Verdict::MissingDevice:
    return "missing-device";
  case Verdict::Software:
    return "cpu-device";
  case Verdict::OldApi:
    return "vulkan-below-1.4";
  case Verdict::Ready:
    return "ready";
  case Verdict::MissingQueue:
    return "missing-queue";
  case Verdict::SceneGraphError:
    return "scene-graph-error";
  case Verdict::Timeout:
    return "timeout";
  case Verdict::WrongPlatform:
    return "wrong-platform";
  }
  return "unknown";
}

// Both the loader and the selected physical device must support 1.4.
constexpr unsigned targetMinor = 4;
constexpr bool supportsTarget(int major, int minor) {
  return major > 1 || (major == 1 && minor >= static_cast<int>(targetMinor));
}

constexpr Verdict classify(bool vulkan, bool handles, bool cpu, unsigned major,
                           unsigned minor) {
  if (!vulkan)
    return Verdict::WrongBackend;
  if (!handles)
    return Verdict::MissingDevice;
  if (cpu)
    return Verdict::Software;
  if (!supportsTarget(static_cast<int>(major), static_cast<int>(minor)))
    return Verdict::OldApi;
  return Verdict::Ready;
}

constexpr bool passed(Verdict result, bool swapped) {
  return result == Verdict::Ready && swapped;
}
} // namespace rnqnx::gpu
