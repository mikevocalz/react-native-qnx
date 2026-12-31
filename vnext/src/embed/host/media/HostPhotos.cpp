// SPDX-License-Identifier: MIT
#include "HostPhotos.h"

#include "../HostTable.h"

#include <charconv>
#include <cstring>

namespace rnqnx::embedhost {
namespace {

/// rnqnx_host_pixels: copies the host's rows, which are valid only during
/// the call, into the QImage `to` points at.
void copyRows(void* to, const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height,
              std::uint32_t stride) {
  auto& image = *static_cast<QImage*>(to);
  if (rgba == nullptr || width == 0 || height == 0 || stride < width * 4) return;
  image = QImage(static_cast<int>(width), static_cast<int>(height), QImage::Format_RGBA8888);
  if (image.isNull()) return;
  for (std::uint32_t y = 0; y < height; ++y) {
    std::memcpy(image.scanLine(static_cast<int>(y)), rgba + static_cast<std::size_t>(y) * stride,
                static_cast<std::size_t>(width) * 4);
  }
}

}  // namespace

std::vector<rnqnx_host_photo> readPhotos() {
  const auto& host = table();
  if (host.photos == nullptr) return {};
  std::vector<rnqnx_host_photo> photos(host.photos(host.context, nullptr, 0));
  if (photos.empty()) return photos;
  const std::uint32_t held = host.photos(host.context, photos.data(), static_cast<std::uint32_t>(photos.size()));
  // The store may have shrunk between the two calls; it cannot have grown
  // past what was written.
  if (held < photos.size()) photos.resize(held);
  return photos;
}

std::optional<std::uint64_t> parsePhotoId(const std::string& assetId) {
  std::uint64_t id = 0;
  const char* end = assetId.data() + assetId.size();
  const auto parsed = std::from_chars(assetId.data(), end, id);
  if (assetId.empty() || parsed.ec != std::errc() || parsed.ptr != end) return std::nullopt;
  return id;
}

std::optional<std::string> photoUrl(std::uint64_t id, bool thumbnail) {
  const auto& host = table();
  if (host.photo_url == nullptr) return std::nullopt;
  char url[1024] = {0};
  if (host.photo_url(host.context, id, thumbnail ? 1 : 0, url, sizeof url) != RNQNX_HOST_OK || url[0] == '\0') {
    return std::nullopt;
  }
  return std::string(url);
}

QImage copyPhotoPixels(std::uint64_t id, std::uint32_t maxEdge, int& result) {
  const auto& host = table();
  if (host.photo_pixels == nullptr) {
    result = RNQNX_HOST_UNREACHABLE;
    return {};
  }
  QImage image;
  result = host.photo_pixels(host.context, id, maxEdge, &copyRows, &image);
  if (result != RNQNX_HOST_OK) return {};
  // The host said OK but handed nothing usable to the sink.
  if (image.isNull()) result = RNQNX_HOST_CORRUPT;
  return image;
}

}  // namespace rnqnx::embedhost
