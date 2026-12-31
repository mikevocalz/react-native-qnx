// SPDX-License-Identifier: MIT
#pragma once

#include <MarathonMedia/HybridPreviewImageSpec.hpp>

#include <QImage>

namespace margelo::nitro::marathon {

/// Edited pixels (RGBA8888) that stay native until JavaScript asks for them.
class HybridPreviewImage final : public HybridPreviewImageSpec {
 public:
  explicit HybridPreviewImage(QImage image);

  double getWidth() override;
  double getHeight() override;
  ArrayBuffer toArrayBuffer() override;

 protected:
  size_t getExternalMemorySize() noexcept override;

 private:
  QImage image_;
};

}  // namespace margelo::nitro::marathon
