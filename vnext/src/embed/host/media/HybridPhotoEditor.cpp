// SPDX-License-Identifier: MIT
#include "HybridPhotoEditor.hpp"

#include "HostError.h"
#include "HostPhotos.h"
#include "HybridEditSession.hpp"

#include <utility>

namespace margelo::nitro::marathon {

using rnqnx::embedhost::rejection;

HybridPhotoEditor::HybridPhotoEditor() : services_(rnqnx::embedhost::RootHostServices::current()) {}

Promise<std::shared_ptr<HybridEditSessionSpec>> HybridPhotoEditor::openSession(const std::string& assetId) {
  using Result = Promise<std::shared_ptr<HybridEditSessionSpec>>;
  const auto id = rnqnx::embedhost::parsePhotoId(assetId);
  if (!id) return Result::rejected(rejection("editor/file-missing", "no photo " + assetId));
  // The host decodes during this call and the library copies the pixels, so
  // nothing of the host's is read after it returns.
  int result = RNQNX_HOST_OK;
  QImage source = rnqnx::embedhost::copyPhotoPixels(*id, 0, result);
  if (result != RNQNX_HOST_OK) {
    return Result::rejected(rejection(result == RNQNX_HOST_MISSING ? "editor/file-missing" : "editor/open-failed",
                                      "photo " + assetId + ", host result " + std::to_string(result)));
  }
  return Result::resolved(std::make_shared<HybridEditSession>(services_, assetId, std::move(source)));
}

}  // namespace margelo::nitro::marathon
