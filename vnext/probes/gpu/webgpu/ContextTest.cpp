#include "QnxPlatformContext.h"
#include <stdexcept>
#include <thread>
#ifdef RNQNX_WEBGPU_QT
#include <QBuffer>
#include <QImage>
#include <QThreadPool>
#endif

using namespace rnqnx::gpu;
static void check(bool state) {
  if (!state)
    throw std::logic_error("check failed");
}
template <class F> void rejects(F action) {
  try {
    action();
  } catch (const std::runtime_error &) {
    return;
  }
  throw std::logic_error("missing error");
}

int main() {
  std::vector<std::function<void()>> jobs;
  auto window = std::make_shared<int>(0);
  std::weak_ptr<int> weak = window;
  bool open = true;
  auto ctx = makePlatformContext({
      [&](auto job) {
        if (!open)
          return false;
        jobs.push_back(std::move(job));
        return true;
      },
      [](std::span<const uint8_t> data) -> rnwgpu::ImageData {
        if (data.front() == 0)
          throw std::runtime_error("decode failed");
        return {{data.front(), 0, 0, 255},
                1,
                1,
                wgpu::TextureFormat::RGBA8Unorm,
                false};
      },
      [](const std::string &, size_t, size_t) {
        return PlatformServices::Bytes{42};
      },
      [weak](void *) { return weak.lock(); },
  });
  int errors = 0, hits = 0;
  auto ok = [&](rnwgpu::ImageData pixels) {
    check(pixels.data[0] == 42);
    ++hits;
  };
  auto fail = [&](std::string reason) {
    check(!reason.empty());
    ++errors;
  };
  uint8_t bytes[]{42};
  ctx->createImageBitmapFromDataAsync(bytes, ok, fail);
  bytes[0] = 0;
  ctx->createImageBitmapFromDataAsync(bytes, ok, fail);
  ctx->createImageBitmapFromDataAsync(bytes, ok, fail);
  check(errors == 1 && hits == 0 && jobs.size() == 2);
  jobs[0]();
  jobs[1]();
  check(errors == 2 && hits == 1);
  ctx->createImageBitmapAsync("a", 0, 1, ok, fail);
  ctx->createImageBitmapAsync("a", -1, 1, ok, fail);
  jobs[2]();
  jobs[3]();
  open = false;
  ctx->createImageBitmapFromDataAsync(bytes, ok, fail);
  ctx->snapshotView({}, ok, {}, fail);
  check(errors == 5 && hits == 2);
  rejects([&] { ctx->createImageBitmap("a", 0, 2); });
  rejects([&] { ctx->retainNativeWindow(&jobs); });
  rejects([&] { ctx->wrapNativeBuffer(nullptr); });
  auto release = ctx->retainNativeWindow(window.get());
  void *ptr = window.get();
  window.reset();
  ctx.reset();
  check(!weak.expired());
  std::thread worker(release, ptr);
  release(ptr);
  worker.join();
  check(weak.expired());
#ifdef RNQNX_WEBGPU_QT
  QThreadPool pool;
  auto qt = makeQtPlatformContext(pool);
  QByteArray data;
  QBuffer buffer(&data);
  check(buffer.open(QIODevice::WriteOnly));
  QImage image(1, 1, QImage::Format_RGBA8888);
  image.fill(QColor(42, 0, 0, 255));
  check(image.save(&buffer, "PNG"));
  qt->createImageBitmapFromDataAsync(
      {reinterpret_cast<const uint8_t *>(data.constData()),
       static_cast<size_t>(data.size())},
      ok, fail);
  check(pool.waitForDone(5000));
  check(hits == 3 && errors == 5);
  rejects([&] { qt->createImageBitmapFromData(bytes); });
#endif
}
