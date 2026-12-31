// SPDX-License-Identifier: MIT
#include "HybridMediaLibrary.hpp"

#include "HostError.h"
#include "HostPhotos.h"
#include "HostSubscription.h"
#include "HostTable.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::rejection;
using rnqnx::embedhost::table;

/// The library code for a host result, or `fallback` when the host gave no
/// closer reason than "failed".
std::string_view libraryCode(int result, std::string_view fallback) {
  switch (result) {
    case RNQNX_HOST_UNREACHABLE:
      return "library/unreachable";
    case RNQNX_HOST_MISSING:
      return "library/file-missing";
    case RNQNX_HOST_CORRUPT:
      return "library/file-corrupt";
    case RNQNX_HOST_FULL:
      return "r1/storage-full";
    default:
      return fallback;
  }
}

/// The albums the library makes from the store's own marks: the store keeps
/// no albums of its own, so these are views of it, never copies. Favourites
/// is a query flag (onlyFavorites), not an album. An app cannot make albums:
/// MediaLibrary has no call for it.
struct AlbumKind {
  const char* id;
  const char* title;
  bool (*holds)(const rnqnx_host_photo&);
};
constexpr AlbumKind kAlbums[] = {
    {"all", "All photos", [](const rnqnx_host_photo&) { return true; }},
    {"camera", "Camera roll",
     [](const rnqnx_host_photo& photo) { return (photo.flags & RNQNX_HOST_PHOTO_SCREENSHOT) == 0; }},
    {"screenshots", "Screenshots",
     [](const rnqnx_host_photo& photo) { return (photo.flags & RNQNX_HOST_PHOTO_SCREENSHOT) != 0; }},
};

const AlbumKind* findAlbum(const std::string& id) {
  for (const AlbumKind& album : kAlbums) {
    if (id == album.id) return &album;
  }
  return nullptr;
}

bool matches(const rnqnx_host_photo& photo, const MediaQuery& query, const AlbumKind* album) {
  const bool trashed = (photo.flags & RNQNX_HOST_PHOTO_TRASHED) != 0;
  if (trashed != query.inTrash) return false;
  if (album != nullptr && !album->holds(photo)) return false;
  return !query.onlyFavorites || (photo.flags & RNQNX_HOST_PHOTO_FAVORITE) != 0;
}

/// A page cursor: where the last page ended and which photo ended it.
struct Cursor {
  std::size_t offset;
  std::uint64_t lastId;

  std::string toString() const { return std::to_string(offset) + ":" + std::to_string(lastId); }

  static std::optional<Cursor> parse(const std::string& text) {
    Cursor cursor{};
    const char* end = text.data() + text.size();
    const auto first = std::from_chars(text.data(), end, cursor.offset);
    if (first.ec != std::errc() || first.ptr == end || *first.ptr != ':') return std::nullopt;
    const auto second = std::from_chars(first.ptr + 1, end, cursor.lastId);
    if (second.ec != std::errc() || second.ptr != end) return std::nullopt;
    return cursor;
  }

  /// Where the next page starts in `photos`. The store may have changed since
  /// the last page, so the photo that ended it is found again; if it is gone
  /// the old offset is the closest answer.
  std::size_t resume(const std::vector<rnqnx_host_photo>& photos) const {
    const auto last = std::find_if(photos.begin(), photos.end(),
                                   [this](const rnqnx_host_photo& photo) { return photo.id == lastId; });
    if (last != photos.end()) return static_cast<std::size_t>(last - photos.begin()) + 1;
    return std::min(offset, photos.size());
  }
};

MediaChangeKind changeKind(std::int64_t hostChange) {
  switch (hostChange) {
    case RNQNX_HOST_CHANGE_INSERTED:
      return MediaChangeKind::INSERTED;
    case RNQNX_HOST_CHANGE_UPDATED:
      return MediaChangeKind::UPDATED;
    case RNQNX_HOST_CHANGE_REMOVED:
      return MediaChangeKind::REMOVED;
    default:
      // RESET, and any change a newer host knows and this library does not:
      // reading everything again is right for both.
      return MediaChangeKind::RESET;
  }
}

}  // namespace

HybridMediaLibrary::HybridMediaLibrary()
    : services_(rnqnx::embedhost::RootHostServices::current()) {}

Promise<MediaPage> HybridMediaLibrary::queryAssets(const MediaQuery& query) {
  using Result = Promise<MediaPage>;
  if (table().photos == nullptr || table().photo_url == nullptr) {
    return Result::rejected(rejection("library/unreachable", "the host lends no photo library"));
  }
  if (!std::isfinite(query.limit) || query.limit < 1) {
    return Result::rejected(rejection("library/failed", "limit must be at least 1"));
  }
  std::optional<Cursor> cursor;
  if (query.after) {
    cursor = Cursor::parse(*query.after);
    if (!cursor) return Result::rejected(rejection("library/failed", "after is not a cursor of this library"));
  }

  // The store holds photos only, so a query for videos, or for an album this
  // library does not make, matches nothing.
  std::vector<rnqnx_host_photo> photos;
  const bool wantsPhotos =
      std::find(query.kinds.begin(), query.kinds.end(), MediaKind::PHOTO) != query.kinds.end();
  const AlbumKind* album = query.albumId ? findAlbum(*query.albumId) : nullptr;
  if (wantsPhotos && (!query.albumId || album != nullptr)) {
    photos = rnqnx::embedhost::readPhotos();
    std::erase_if(photos, [&](const rnqnx_host_photo& photo) { return !matches(photo, query, album); });
    // The host lists newest first.
    if (query.sort == MediaSort::OLDEST) std::reverse(photos.begin(), photos.end());
  }

  const std::size_t start = cursor ? cursor->resume(photos) : 0;
  const std::size_t limit = static_cast<std::size_t>(std::min(query.limit, 10000.0));
  const std::size_t end = std::min(photos.size(), start + limit);

  std::vector<MediaAsset> assets;
  assets.reserve(end - start);
  for (std::size_t i = start; i < end; ++i) {
    const rnqnx_host_photo& photo = photos[i];
    auto uri = rnqnx::embedhost::photoUrl(photo.id, false);
    if (!uri) {
      return Result::rejected(
          rejection("library/failed", "the host gave no URL for photo " + std::to_string(photo.id)));
    }
    const bool trashed = (photo.flags & RNQNX_HOST_PHOTO_TRASHED) != 0;
    assets.emplace_back(
        std::to_string(photo.id), MediaKind::PHOTO, static_cast<double>(photo.width),
        static_cast<double>(photo.height), static_cast<double>(photo.created_ms), std::nullopt,
        (photo.flags & RNQNX_HOST_PHOTO_FAVORITE) != 0, trashed,
        trashed && photo.trash_expires_ms != 0 ? std::optional<double>(static_cast<double>(photo.trash_expires_ms))
                                               : std::nullopt,
        rnqnx::embedhost::photoUrl(photo.id, true), std::move(*uri));
  }
  std::optional<std::string> next;
  if (end < photos.size() && end > start) next = Cursor{end, photos[end - 1].id}.toString();
  return Result::resolved(MediaPage(std::move(assets), std::move(next), static_cast<double>(photos.size())));
}

Promise<std::vector<MediaAlbum>> HybridMediaLibrary::getAlbums() {
  using Result = Promise<std::vector<MediaAlbum>>;
  if (table().photos == nullptr || table().photo_url == nullptr) {
    return Result::rejected(rejection("library/unreachable", "the host lends no photo library"));
  }
  std::vector<rnqnx_host_photo> photos = rnqnx::embedhost::readPhotos();
  std::erase_if(photos, [](const rnqnx_host_photo& photo) { return (photo.flags & RNQNX_HOST_PHOTO_TRASHED) != 0; });
  std::vector<MediaAlbum> albums;
  for (const AlbumKind& kind : kAlbums) {
    std::size_t count = 0;
    const rnqnx_host_photo* cover = nullptr;  // The host lists newest first.
    for (const rnqnx_host_photo& photo : photos) {
      if (!kind.holds(photo)) continue;
      if (cover == nullptr) cover = &photo;
      ++count;
    }
    // All photos and Camera roll always show; Screenshots only once there is one.
    if (count == 0 && std::string_view(kind.id) == "screenshots") continue;
    albums.emplace_back(kind.id, kind.title, static_cast<double>(count),
                        cover != nullptr ? std::optional<std::string>(std::to_string(cover->id)) : std::nullopt,
                        cover != nullptr ? rnqnx::embedhost::photoUrl(cover->id, true) : std::nullopt);
  }
  return Result::resolved(std::move(albums));
}

bool HybridMediaLibrary::getCanFavorite() {
  return table().photo_change != nullptr && rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_FAVORITES);
}

Promise<void> HybridMediaLibrary::setFavorite(const std::vector<std::string>& assetIds, bool isFavorite) {
  return change(assetIds, isFavorite ? RNQNX_HOST_PHOTO_FAVORITE_ON : RNQNX_HOST_PHOTO_FAVORITE_OFF,
                RNQNX_HOST_FEATURE_FAVORITES, "library/favorite-failed");
}

Promise<void> HybridMediaLibrary::trash(const std::vector<std::string>& assetIds) {
  return change(assetIds, RNQNX_HOST_PHOTO_TRASH, RNQNX_HOST_FEATURE_TRASH, "library/delete-failed");
}

Promise<void> HybridMediaLibrary::restore(const std::vector<std::string>& assetIds) {
  return change(assetIds, RNQNX_HOST_PHOTO_RESTORE, RNQNX_HOST_FEATURE_TRASH, "library/restore-failed");
}

Promise<void> HybridMediaLibrary::deletePermanently(const std::vector<std::string>& assetIds) {
  return change(assetIds, RNQNX_HOST_PHOTO_ERASE, 0, "library/delete-failed");
}

Promise<void> HybridMediaLibrary::change(const std::vector<std::string>& assetIds, std::uint32_t operation,
                                         std::uint32_t feature, std::string_view failureCode) {
  const auto& host = table();
  if (host.photo_change == nullptr) {
    return Promise<void>::rejected(rejection("library/unreachable", "the host lends no photo library"));
  }
  if (feature != 0 && !rnqnx::embedhost::hasFeature(feature)) {
    return Promise<void>::rejected(rejection(failureCode, "the host's library cannot do this"));
  }
  for (const std::string& assetId : assetIds) {
    const auto id = rnqnx::embedhost::parsePhotoId(assetId);
    if (!id) return Promise<void>::rejected(rejection("library/file-missing", "no photo " + assetId));
    const int result = host.photo_change(host.context, *id, operation);
    if (result != RNQNX_HOST_OK) {
      return Promise<void>::rejected(rejection(
          libraryCode(result, failureCode), "photo " + assetId + ", host result " + std::to_string(result)));
    }
  }
  return Promise<void>::resolved();
}

Promise<StorageCapacity> HybridMediaLibrary::getCapacity() {
  using Result = Promise<StorageCapacity>;
  const auto& host = table();
  if (host.capacity == nullptr) {
    return Result::rejected(rejection("library/unreachable", "the host reports no storage"));
  }
  rnqnx_host_capacity capacity{};
  const int result = host.capacity(host.context, &capacity);
  if (result != RNQNX_HOST_OK) {
    return Result::rejected(
        rejection(libraryCode(result, "library/failed"), "host result " + std::to_string(result)));
  }
  return Result::resolved(StorageCapacity(static_cast<double>(capacity.total_bytes),
                                          static_cast<double>(capacity.free_bytes),
                                          static_cast<double>(capacity.library_bytes)));
}

ListenerSubscription HybridMediaLibrary::addOnChangedListener(
    const Callback<void(const MediaChange& /* change */)>& onChanged) {
  const auto id = services_->addEventSink([onChanged](std::uint32_t kind, std::int64_t a, std::int64_t b) {
    if (kind != RNQNX_HOST_EVENT_PHOTOS) return;
    const MediaChangeKind change = changeKind(a);
    std::vector<std::string> ids;
    if (change != MediaChangeKind::RESET) ids.push_back(std::to_string(static_cast<std::uint64_t>(b)));
    // As its own JavaScript task: the host may report a change from inside
    // the call that made it, while the app's JavaScript is still running.
    onChanged.callAndForget(MediaChange(change, std::move(ids)));
  });
  return rnqnx::embedhost::makeSubscription<ListenerSubscription>(services_, id);
}

}  // namespace margelo::nitro::marathon
