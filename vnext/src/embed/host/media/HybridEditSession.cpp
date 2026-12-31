// SPDX-License-Identifier: MIT
#include "HybridEditSession.hpp"

#include "EditPixels.h"
#include "HostError.h"
#include "HostPhotos.h"
#include "HostTable.h"
#include "HybridPreviewImage.hpp"
#include "react-native-qnx/views/DecodedImageCache.h"
#include "react-native-qnx/views/QnxImageProvider.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <utility>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::rejection;
using rnqnx::views::DecodedImageCache;

/// The longest side a render may have. A photo is far smaller; the bound
/// keeps a wild number from JavaScript out of the integer maths.
constexpr double kMaxEdge = 16384;

std::uint64_t nextSerial() {
  static std::atomic<std::uint64_t> next{1};
  return next.fetch_add(1);
}

}  // namespace

HybridEditSession::HybridEditSession(std::shared_ptr<rnqnx::embedhost::RootHostServices> services,
                                     std::string assetId, QImage source)
    : services_(std::move(services)),
      assetId_(std::move(assetId)),
      source_(std::move(source)),
      sourceWidth_(source_.width()),
      sourceHeight_(source_.height()),
      serial_(nextSerial()) {}

HybridEditSession::~HybridEditSession() {
  dropPreview();
}

std::string HybridEditSession::getSourceAssetId() {
  return assetId_;
}

double HybridEditSession::getSourceWidthPx() {
  return sourceWidth_;
}

double HybridEditSession::getSourceHeightPx() {
  return sourceHeight_;
}

void HybridEditSession::dispose() {
  source_ = QImage();
  dropPreview();
}

size_t HybridEditSession::getExternalMemorySize() noexcept {
  return static_cast<size_t>(source_.sizeInBytes());
}

void HybridEditSession::dropPreview() {
  if (previewKey_.isEmpty()) return;
  DecodedImageCache::shared().remove(previewKey_);
  previewKey_.clear();
}

void HybridEditSession::render(const EditRecipe& recipe, int maxEdge, std::function<void(QImage)> done) {
  // The worker belongs to `services` and is joined before `services` goes, so
  // the plain pointer outlives the job. The QImage copy shares the pixels;
  // the job only reads them.
  auto* services = services_.get();
  services_->runOnWorker([services, source = source_, recipe, maxEdge, done = std::move(done)]() mutable {
    QImage result;
    try {
      result = rnqnx::embedhost::applyRecipe(source, recipe, maxEdge);
    } catch (const std::exception&) {
      // Out of memory for the copy: reported as a failed render below.
    }
    services->runOnGui([done = std::move(done), result = std::move(result)]() mutable { done(std::move(result)); });
  });
}

Promise<std::shared_ptr<HybridPreviewImageSpec>> HybridEditSession::renderPreview(const EditRecipe& recipe,
                                                                                  double maxEdgePx) {
  using Result = Promise<std::shared_ptr<HybridPreviewImageSpec>>;
  if (source_.isNull()) return Result::rejected(rejection("editor/preview-failed", "the session is disposed"));
  if (!std::isfinite(maxEdgePx) || maxEdgePx < 1) {
    return Result::rejected(rejection("editor/preview-failed", "maxEdgePx must be at least 1"));
  }
  auto promise = Result::pending();
  render(recipe, static_cast<int>(std::min(maxEdgePx, kMaxEdge)), [promise](QImage image) {
    if (image.isNull()) {
      promise.reject(rejection("editor/preview-failed", "the edit could not be rendered"));
      return;
    }
    promise.resolve(std::make_shared<HybridPreviewImage>(std::move(image)));
  });
  return promise;
}

Promise<PreviewFile> HybridEditSession::renderPreviewToFile(const EditRecipe& recipe, double maxEdgePx) {
  using Result = Promise<PreviewFile>;
  if (source_.isNull()) return Result::rejected(rejection("editor/preview-failed", "the session is disposed"));
  if (!std::isfinite(maxEdgePx) || maxEdgePx < 1) {
    return Result::rejected(rejection("editor/preview-failed", "maxEdgePx must be at least 1"));
  }
  auto promise = Result::pending();
  // The session may be collected while the worker renders; the preview then
  // has no owner to drop it, so it is not published.
  std::weak_ptr<HybridEditSession> weak = shared_cast<HybridEditSession>();
  render(recipe, static_cast<int>(std::min(maxEdgePx, kMaxEdge)), [promise, weak](QImage image) {
    const auto self = weak.lock();
    if (image.isNull() || !self || self->source_.isNull()) {
      promise.reject(rejection("editor/preview-failed", "the edit could not be rendered"));
      return;
    }
    // A new key for every render: Qt Quick caches pixmaps by URL, so a reused
    // URL would keep showing the previous edit.
    const QString key = QStringLiteral("rnqnx-embed-preview/%1/%2").arg(self->serial_).arg(++self->previewCount_);
    auto& cache = DecodedImageCache::shared();
    cache.insert(key, std::move(image));
    if (!cache.contains(key)) {
      promise.reject(rejection("editor/preview-failed", "the preview is larger than the image cache"));
      return;
    }
    self->dropPreview();
    self->previewKey_ = key;
    // The URL the library's own image provider serves the cache under.
    const QString url = QStringLiteral("image://%1/cache/%2")
                            .arg(QLatin1String(rnqnx::views::QnxImageProvider::providerId()),
                                 DecodedImageCache::key(key));
    promise.resolve(PreviewFile(url.toStdString()));
  });
  return promise;
}

Promise<ExportResult> HybridEditSession::exportCopy(const EditRecipe& recipe, const ExportOptions& options) {
  using Result = Promise<ExportResult>;
  if (source_.isNull()) return Result::rejected(rejection("editor/save-failed", "the session is disposed"));
  if (rnqnx::embedhost::table().photo_add == nullptr) {
    return Result::rejected(rejection("editor/save-failed", "the host cannot store photos"));
  }
  if (!std::isfinite(options.quality) || (options.maxEdgePx && !(*options.maxEdgePx >= 1))) {
    return Result::rejected(rejection("editor/save-failed", "quality and maxEdgePx must be numbers"));
  }
  // 0..1 from JavaScript, 1..100 for the host. Clamped first: a huge number
  // does not survive the rounding.
  const auto quality = static_cast<std::uint32_t>(std::lround(std::clamp(options.quality, 0.01, 1.0) * 100.0));
  const int maxEdge = options.maxEdgePx ? static_cast<int>(std::min(*options.maxEdgePx, kMaxEdge)) : 0;
  auto promise = Result::pending();
  render(recipe, maxEdge, [promise, quality](const QImage& image) {
    if (image.isNull()) {
      promise.reject(rejection("editor/save-failed", "the edit could not be rendered"));
      return;
    }
    // Read again here: the host may have replaced its table while the worker ran.
    const auto& host = rnqnx::embedhost::table();
    if (host.photo_add == nullptr) {
      promise.reject(rejection("editor/save-failed", "the host cannot store photos"));
      return;
    }
    std::uint64_t id = 0;
    const int result = host.photo_add(host.context, image.constBits(), static_cast<std::uint32_t>(image.width()),
                                      static_cast<std::uint32_t>(image.height()),
                                      static_cast<std::uint32_t>(image.bytesPerLine()), quality, &id);
    if (result != RNQNX_HOST_OK) {
      promise.reject(rejection(result == RNQNX_HOST_FULL ? "storage/full" : "editor/save-failed",
                               "host result " + std::to_string(result)));
      return;
    }
    auto uri = rnqnx::embedhost::photoUrl(id, false);
    if (!uri) {
      promise.reject(rejection("editor/save-failed",
                               "stored as photo " + std::to_string(id) + ", but the host gave no URL for it"));
      return;
    }
    promise.resolve(ExportResult(std::to_string(id), std::move(*uri)));
  });
  return promise;
}

}  // namespace margelo::nitro::marathon
