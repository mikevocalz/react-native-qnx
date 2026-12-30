// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonMedia/HybridMediaLibrarySpec.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace margelo::nitro::marathon {

/// marathon.MediaLibrary over the host's photo store. Every call reads or
/// changes the store through the host table, on the GUI thread.
class HybridMediaLibrary final : public HybridMediaLibrarySpec {
 public:
  HybridMediaLibrary();

  bool getCanFavorite() override;
  Promise<MediaPage> queryAssets(const MediaQuery& query) override;
  Promise<std::vector<MediaAlbum>> getAlbums() override;
  Promise<void> setFavorite(const std::vector<std::string>& assetIds, bool isFavorite) override;
  Promise<void> trash(const std::vector<std::string>& assetIds) override;
  Promise<void> restore(const std::vector<std::string>& assetIds) override;
  Promise<void> deletePermanently(const std::vector<std::string>& assetIds) override;
  Promise<StorageCapacity> getCapacity() override;
  ListenerSubscription addOnChangedListener(
      const Callback<void(const MediaChange& /* change */)>& onChanged) override;

 private:
  /// Asks the host for `operation` on each photo in turn and stops at the
  /// first it refuses. `feature` is the RNQNX_HOST_FEATURE_* bit the operation
  /// needs (0 for none); `failureCode` is the code of a refusal the host gave
  /// no closer reason for.
  Promise<void> change(const std::vector<std::string>& assetIds, std::uint32_t operation,
                       std::uint32_t feature, std::string_view failureCode);

  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::marathon
