// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonMedia/HybridEditSessionSpec.hpp>

#include <QImage>
#include <QString>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace margelo::nitro::marathon {

/// One photo, decoded by the host, open for editing. Renders run on the
/// app's worker thread on this session's copy of the pixels; storing the
/// result is a host call on the GUI thread.
class HybridEditSession final : public HybridEditSessionSpec {
 public:
  HybridEditSession(std::shared_ptr<rnqnx::embedhost::RootHostServices> services, std::string assetId,
                    QImage source);
  ~HybridEditSession() override;

  std::string getSourceAssetId() override;
  double getSourceWidthPx() override;
  double getSourceHeightPx() override;
  Promise<std::shared_ptr<HybridPreviewImageSpec>> renderPreview(const EditRecipe& recipe,
                                                                 double maxEdgePx) override;
  Promise<PreviewFile> renderPreviewToFile(const EditRecipe& recipe, double maxEdgePx) override;
  Promise<ExportResult> exportCopy(const EditRecipe& recipe, const ExportOptions& options) override;
  /// Releases the decoded photo and the preview served to <Image>.
  void dispose() override;

 protected:
  size_t getExternalMemorySize() noexcept override;

 private:
  /// Renders `recipe` on the worker and hands the result to `done` on the GUI
  /// thread. A null image means the render failed. `done` is dropped if the
  /// app is unmounted first.
  void render(const EditRecipe& recipe, int maxEdge, std::function<void(QImage)> done);
  void dropPreview();

  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
  std::string assetId_;
  QImage source_;
  int sourceWidth_;
  int sourceHeight_;
  /// Tells this session's previews apart from every other session's.
  std::uint64_t serial_;
  std::uint64_t previewCount_{0};
  /// The cache key of the preview <Image> may be showing; empty when none.
  QString previewKey_;
};

}  // namespace margelo::nitro::marathon
