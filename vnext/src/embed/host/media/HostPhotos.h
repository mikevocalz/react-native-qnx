// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/embed/rnqnx_embed_host.h"

#include <QImage>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rnqnx::embedhost {

/// Every photo the host's store holds, newest first. Empty when the host
/// lends no library. GUI thread, like every function here.
std::vector<rnqnx_host_photo> readPhotos();

/// The store id an asset id names, or nothing when it is not a number.
std::optional<std::uint64_t> parsePhotoId(const std::string& assetId);

/// The URL an <Image> loads the photo (or its thumbnail) from, or nothing
/// when the host has none.
std::optional<std::string> photoUrl(std::uint64_t id, bool thumbnail);

/// The host's decoded pixels of a photo as an image of the library's own
/// (RGBA8888). `result` receives the host's result code; the image is null
/// unless that is RNQNX_HOST_OK. `maxEdge` 0 asks for full size.
QImage copyPhotoPixels(std::uint64_t id, std::uint32_t maxEdge, int& result);

}  // namespace rnqnx::embedhost
