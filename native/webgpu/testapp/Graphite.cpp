// Exercise the Skia revision used by react-native-skia v3.10.1 on our existing
// Dawn device. A WebGPU copy verifies that Skia submitted to the shared queue.
#include "Scenarios.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkPaint.h"
#include "include/core/SkSurface.h"
#include "include/gpu/graphite/BackendTexture.h"
#include "include/gpu/graphite/Context.h"
#include "include/gpu/graphite/ContextOptions.h"
#include "include/gpu/graphite/Recorder.h"
#include "include/gpu/graphite/Recording.h"
#include "include/gpu/graphite/Surface.h"
#include "include/gpu/graphite/dawn/DawnBackendContext.h"
#include "include/gpu/graphite/dawn/DawnGraphiteTypes.h"

namespace rnqnx::webgpu {

bool drawGraphite(const GpuContext& gpu, std::string& error) {
  using namespace skgpu::graphite;
  auto fail = [&](const char* message) {
    error = message;
    return false;
  };
  DawnBackendContext backend{gpu.instance(), gpu.device(), gpu.queue()};
  auto context = ContextFactory::MakeDawn(backend, ContextOptions{});
  if (!context) return fail("Graphite Dawn context creation failed");
  auto recorder = context->makeRecorder();
  if (!recorder) return fail("Graphite recorder creation failed");

  wgpu::TextureDescriptor desc{};
  desc.size = {64, 64, 1};
  desc.format = wgpu::TextureFormat::RGBA8Unorm;
  desc.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding |
               wgpu::TextureUsage::CopySrc | wgpu::TextureUsage::CopyDst;
  auto texture = gpu.device().CreateTexture(&desc);
  if (!texture) return fail("Dawn texture creation failed");
  auto target = BackendTextures::MakeDawn(texture.Get());
  auto surface = SkSurfaces::WrapBackendTexture(recorder.get(), target, nullptr, nullptr);
  if (!surface) return fail("Graphite could not wrap Dawn texture");
  auto* canvas = surface->getCanvas();
  canvas->clear(SK_ColorBLUE);
  SkPaint paint;
  paint.setColor(SK_ColorRED);
  canvas->drawCircle(32, 32, 16, paint);
  auto recording = recorder->snap();
  if (!recording) return fail("Graphite recording failed");
  InsertRecordingInfo insert{};
  insert.fRecording = recording.get();
  if (!context->insertRecording(insert) || !context->submit())
    return fail("Graphite submission failed");

  Image image;
  if (!readbackTexture(gpu, texture, 64, 64, false, image, error)) return false;
  const auto center = image.at(32, 32);
  const auto edge = image.at(2, 2);
  if (center.r != 255 || center.g || center.b || center.a != 255 ||
      edge.r || edge.g || edge.b != 255 || edge.a != 255)
    return fail("expected red center and blue background");
  return true;
}

}  // namespace rnqnx::webgpu
