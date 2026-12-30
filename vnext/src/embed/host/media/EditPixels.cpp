// SPDX-License-Identifier: MIT
#include "EditPixels.h"

#include <QRect>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rnqnx::embedhost {
namespace {

using margelo::nitro::marathon::CropRect;
using margelo::nitro::marathon::EditFilter;
using margelo::nitro::marathon::EditRecipe;

double clampUnit(double value) {
  return std::isfinite(value) ? std::clamp(value, -1.0, 1.0) : 0.0;
}

/// The crop in pixels: inside the image and at least one pixel each way.
QRect cropPixels(const QImage& image, const CropRect& crop) {
  const auto edge = [](double fraction, int size) {
    const double safe = std::isfinite(fraction) ? std::clamp(fraction, 0.0, 1.0) : 0.0;
    return static_cast<int>(std::lround(safe * size));
  };
  const int left = std::min(edge(crop.x, image.width()), image.width() - 1);
  const int top = std::min(edge(crop.y, image.height()), image.height() - 1);
  const int right = std::max(edge(crop.x + crop.width, image.width()), left + 1);
  const int bottom = std::max(edge(crop.y + crop.height, image.height()), top + 1);
  return QRect(left, top, right - left, bottom - top);
}

/// The colour steps as one function of a pixel, in 0..255 floats.
struct Colour {
  double gain;      // exposure: one stop either way at -1 and 1
  double contrast;  // slope around mid grey
  double red;       // warmth: red up and blue down, or the reverse
  double blue;
  double saturation;

  explicit Colour(const EditRecipe& recipe) {
    double warmth = clampUnit(recipe.warmth);
    saturation = 1.0;
    switch (recipe.filter) {
      case EditFilter::NONE:
        break;
      case EditFilter::MONO:
        saturation = 0.0;
        break;
      case EditFilter::WARM:
        warmth = std::clamp(warmth + 0.5, -1.0, 1.0);
        break;
      case EditFilter::COOL:
        warmth = std::clamp(warmth - 0.5, -1.0, 1.0);
        break;
      case EditFilter::VIVID:
        saturation = 1.35;
        break;
    }
    gain = std::pow(2.0, clampUnit(recipe.exposure));
    contrast = 1.0 + clampUnit(recipe.contrast);
    red = 1.0 + 0.2 * warmth;
    blue = 1.0 - 0.2 * warmth;
  }

  bool isIdentity() const {
    return gain == 1.0 && contrast == 1.0 && red == 1.0 && blue == 1.0 && saturation == 1.0;
  }

  static std::uint8_t toByte(double value) {
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0, 255.0)));
  }

  void apply(std::uint8_t* pixel) const {
    double r = pixel[0] * gain;
    double g = pixel[1] * gain;
    double b = pixel[2] * gain;
    r = (r - 127.5) * contrast + 127.5;
    g = (g - 127.5) * contrast + 127.5;
    b = (b - 127.5) * contrast + 127.5;
    r *= red;
    b *= blue;
    // Rec. 709 luma: what the eye takes as the pixel's brightness.
    const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    pixel[0] = toByte(luma + (r - luma) * saturation);
    pixel[1] = toByte(luma + (g - luma) * saturation);
    pixel[2] = toByte(luma + (b - luma) * saturation);
  }
};

}  // namespace

QImage applyRecipe(const QImage& source, const EditRecipe& recipe, int maxEdge) {
  QImage image = source.convertToFormat(QImage::Format_RGBA8888);
  if (image.isNull()) return image;
  if (recipe.crop) image = image.copy(cropPixels(image, *recipe.crop));

  const double requested = std::isfinite(recipe.rotationQuarterTurns) ? recipe.rotationQuarterTurns : 0.0;
  const int turns = ((static_cast<int>(std::lround(requested)) % 4) + 4) % 4;
  if (turns != 0) image = image.transformed(QTransform().rotate(90.0 * turns));
  if (recipe.flipped) image = image.flipped(Qt::Horizontal);

  const int longer = std::max(image.width(), image.height());
  if (maxEdge > 0 && longer > maxEdge) {
    // 64-bit: a wide image times the edge does not fit an int.
    const auto side = [maxEdge, longer](int pixels) {
      return std::max(1, static_cast<int>(static_cast<std::int64_t>(pixels) * maxEdge / longer));
    };
    image = image.scaled(side(image.width()), side(image.height()), Qt::IgnoreAspectRatio,
                         Qt::SmoothTransformation);
  }
  // transformed() and scaled() may pick another format for their result, and
  // the colour steps below read the bytes as R, G, B, A.
  image = image.convertToFormat(QImage::Format_RGBA8888);

  const Colour colour(recipe);
  if (!colour.isIdentity()) {
    // Scaled first: the colour steps then touch only the pixels that are kept.
    for (int y = 0; y < image.height(); ++y) {
      std::uint8_t* row = image.scanLine(y);
      for (int x = 0; x < image.width(); ++x) colour.apply(row + x * 4);
    }
  }
  return image;
}

}  // namespace rnqnx::embedhost
