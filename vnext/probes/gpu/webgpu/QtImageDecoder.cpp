#include "QnxPlatformContext.h"
#include <QBuffer>
#include <QImageReader>
#include <QThreadPool>
#include <stdexcept>

namespace rnqnx::gpu {
namespace {
rnwgpu::ImageData decode(std::span<const uint8_t> bytes) {
  auto data =
      QByteArray::fromRawData(reinterpret_cast<const char *>(bytes.data()),
                              static_cast<qsizetype>(bytes.size()));
  QBuffer buffer(&data);
  if (!buffer.open(QIODevice::ReadOnly))
    throw std::runtime_error("Image input unavailable");
  const auto format = QImageReader::imageFormat(&buffer);
  if (format != "png" && format != "jpeg")
    throw std::runtime_error("Expected PNG or JPEG");
  QImageReader reader(&buffer, format);
  const QSize size = reader.size();
  if (size.isEmpty() || size.width() > 4096 || size.height() > 4096)
    throw std::runtime_error("Invalid image dimensions");
  const QImage image = reader.read().convertToFormat(QImage::Format_RGBA8888);
  if (image.isNull() || image.size() != size ||
      image.bytesPerLine() != size.width() * 4)
    throw std::runtime_error("Failed to decode tightly packed RGBA image");
  return {{image.constBits(), image.constBits() + image.sizeInBytes()},
          static_cast<size_t>(image.width()),
          static_cast<size_t>(image.height()),
          wgpu::TextureFormat::RGBA8Unorm,
          false};
}
} // namespace
std::shared_ptr<rnwgpu::PlatformContext>
makeQtPlatformContext(QThreadPool &pool) {
  return makePlatformContext({[&pool](std::function<void()> job) {
                                pool.start(std::move(job));
                                return true;
                              },
                              decode,
                              {},
                              {}});
}
} // namespace rnqnx::gpu
