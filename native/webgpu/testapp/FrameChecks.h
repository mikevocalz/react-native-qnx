// Pixel and error checks shared by the test app's stages.
#pragma once

#include <dawn/webgpu_cpp.h>

#include "Check.h"
#include "GpuContext.h"
#include "Scenarios.h"

namespace rnqnx::webgpu {

inline constexpr wgpu::Color kBlue{0.0, 0.0, 1.0, 1.0};
inline constexpr Rgba8 kBlue8{0, 0, 255, 255};
inline constexpr wgpu::Color kGreen{0.0, 0.5, 0.0, 1.0};
inline constexpr Rgba8 kGreen8{0, 128, 0, 255};

// Checks the corner holds the clear color and the center the triangle's red.
void checkFrame(Report& report, const Image& image, Rgba8 clear, bool triangle, const char* what);

// Drains and reports Dawn's uncaptured errors; fails the open stage if any.
void expectNoUncapturedErrors(GpuContext& gpu, Report& report, const char* where);

}  // namespace rnqnx::webgpu
