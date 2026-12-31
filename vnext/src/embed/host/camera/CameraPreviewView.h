// SPDX-License-Identifier: MIT
#pragma once

#include <QQuickItem>

namespace rnqnx::views {
class QtQuickItemFactory;
}
namespace rnqnx::fabric {
class ShadowViewMutationAdapter;
}

namespace rnqnx::embedhost {

/// The Fabric component an app mounts for the live viewfinder
/// ("MarathonCameraPreview": a View with no props of its own). Its Qt item
/// asks the host for its live picture (rnqnx_embed_host camera_preview) when
/// it reaches a window and hands it back when it goes away. Frames go from the
/// host's camera into the host's own item: no pixels cross the table and no
/// JavaScript runs per frame. A host without camera_preview leaves it empty.
class CameraPreviewHost : public QQuickItem {
  Q_OBJECT

 public:
  explicit CameraPreviewHost(QQuickItem* parent = nullptr);
  ~CameraPreviewHost() override;

 protected:
  void itemChange(ItemChange change, const ItemChangeData& value) override;

 private:
  void release();
  void* preview_{nullptr};
};

/// Adds the component's descriptor to the React host's registry, once per
/// process, before the first host installs its component provider.
void registerCameraPreviewComponent();

/// Declares the QML type behind the component and maps the component to it,
/// for one mounted root.
void registerCameraPreviewView(views::QtQuickItemFactory& factory);
void mapCameraPreviewView(fabric::ShadowViewMutationAdapter& adapter);

}  // namespace rnqnx::embedhost
