#pragma once

#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/QtTouchDispatcher.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"

#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QSizeF>

namespace rnqnx::runtime {
class QtReactHost;
}
namespace rnqnx::views {
class QtQuickItemFactory;
}

namespace rnqnx::embed {

/// Everything that ties one React Native surface to a Qt Quick item: the
/// mounting layer that parents React's views to `rootItem`, the mutation
/// adapter, and the touch dispatcher. Both the standalone runner (which passes
/// its window's content item) and `ReactRoot` (which passes an item inside
/// someone else's scene) build their surface through this class, so neither
/// path assumes the surface is the whole window.
///
/// GUI thread only. `rootItem` and `factory` are borrowed and must outlive
/// this object. Construct it before the `QtReactHost` that mounts into it and
/// destroy it after: stopping the host's surface still removes views and
/// touch targets.
class SurfaceRoot final {
 public:
  SurfaceRoot(views::QtQuickItemFactory& factory, QQuickItem& rootItem,
              facebook::react::SurfaceId surfaceId);
  ~SurfaceRoot();

  SurfaceRoot(const SurfaceRoot&) = delete;
  SurfaceRoot& operator=(const SurfaceRoot&) = delete;

  QQuickItem& rootItem() const noexcept { return layer_.rootItem(); }
  fabric::QtQuickMountingLayer& layer() noexcept { return layer_; }
  fabric::ShadowViewMutationAdapter& adapter() noexcept { return adapter_; }
  fabric::QtTouchDispatcher& touchDispatcher() noexcept { return touch_; }
  facebook::react::SurfaceId surfaceId() const noexcept { return surfaceId_; }

  /// The size React lays the surface out at: the root item's size, or the
  /// window's when the root is the window's content item (its size lags the
  /// window's until the window is shown).
  QSizeF size() const;

  /// Device pixels per logical pixel of the root's window, 1 when the root
  /// is in no window.
  float devicePixelRatio() const;

 private:
  void attachWindow(QQuickWindow* window);

  facebook::react::SurfaceId surfaceId_;
  fabric::QtQuickMountingLayer layer_;
  fabric::ShadowViewMutationAdapter adapter_;
  fabric::QtTouchDispatcher touch_;
  QPointer<QQuickWindow> filteredWindow_;
  QMetaObject::Connection windowChanged_;
};

/// Keeps a started surface laid out at its root's size: on every size change
/// of the root (or of the window, for a content-item root) it resizes the
/// surface, reports the new size to `Dimensions`, and re-lays out modals.
/// Changes in one event-loop turn are coalesced into one layout.
///
/// Destroy it before `host`. It is a QObject so callers can tie other
/// per-host connections to its lifetime.
class SurfaceSizeFollower final : public QObject {
 public:
  SurfaceSizeFollower(SurfaceRoot& surface, runtime::QtReactHost& host);
  /// For a surface wired without SurfaceRoot. `root`, `host` and `adapter`
  /// must outlive the follower.
  SurfaceSizeFollower(QQuickItem& root, facebook::react::SurfaceId surfaceId,
                      runtime::QtReactHost& host, fabric::ShadowViewMutationAdapter& adapter);
  ~SurfaceSizeFollower() override;

 private:
  void schedule();
  void apply();

  QQuickItem& root_;
  facebook::react::SurfaceId surfaceId_;
  runtime::QtReactHost& host_;
  fabric::ShadowViewMutationAdapter& adapter_;
  bool pending_{false};
};

}  // namespace rnqnx::embed
