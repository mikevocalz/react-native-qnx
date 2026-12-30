// SPDX-License-Identifier: MIT
#include "HybridPreviewImage.hpp"

#include <utility>

namespace margelo::nitro::marathon {

HybridPreviewImage::HybridPreviewImage(QImage image) : image_(std::move(image)) {}

double HybridPreviewImage::getWidth() {
  return image_.width();
}

double HybridPreviewImage::getHeight() {
  return image_.height();
}

ArrayBuffer HybridPreviewImage::toArrayBuffer() {
  if (image_.isNull()) return ArrayBuffer::empty();
  // RGBA8888 rows are four bytes a pixel with no padding, so the image's
  // bytes are the buffer. Copied: JavaScript may write into its buffer, and
  // an edit that changed nothing shares these pixels with the open session.
  return ArrayBuffer::copy(image_.constBits(), static_cast<size_t>(image_.sizeInBytes()));
}

size_t HybridPreviewImage::getExternalMemorySize() noexcept {
  return static_cast<size_t>(image_.sizeInBytes());
}

}  // namespace margelo::nitro::marathon
