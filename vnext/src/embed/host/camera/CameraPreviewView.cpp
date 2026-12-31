// SPDX-License-Identifier: MIT
#include "CameraPreviewView.h"

#include "../HostTable.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QQmlEngine>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>

namespace facebook::react {

inline constexpr const char MarathonCameraPreviewComponentName[] = "MarathonCameraPreview";
using MarathonCameraPreviewShadowNode = ConcreteViewShadowNode<MarathonCameraPreviewComponentName, ViewProps>;
using MarathonCameraPreviewComponentDescriptor = ConcreteComponentDescriptor<MarathonCameraPreviewShadowNode>;

}  // namespace facebook::react

namespace rnqnx::embedhost {
namespace {

constexpr const char* kComponent = "MarathonCameraPreview";

// The View props (background, radius, clip) land on the outer Item like on
// any View; the host's picture fills the inner item.
constexpr const char* kPreviewSource =
    "import QtQuick\n"
    "import Rnqnx.CameraPreview\n"
    "Item {\n"
    "  clip: true\n"
    "  property color backgroundColor: \"transparent\"\n"
    "  property real radius: 0\n"
    "  Rectangle { anchors.fill: parent; color: parent.backgroundColor; radius: parent.radius }\n"
    "  CameraPreviewHost { anchors.fill: parent }\n"
    "}\n";

}  // namespace

CameraPreviewHost::CameraPreviewHost(QQuickItem* parent) : QQuickItem(parent) {}

CameraPreviewHost::~CameraPreviewHost() { release(); }

void CameraPreviewHost::itemChange(ItemChange change, const ItemChangeData& value) {
  QQuickItem::itemChange(change, value);
  if (change != ItemSceneChange) return;
  if (value.window == nullptr) {
    release();
    return;
  }
  const auto& host = table();
  if (preview_ == nullptr && host.camera_preview != nullptr) preview_ = host.camera_preview(host.context, this);
}

void CameraPreviewHost::release() {
  if (preview_ == nullptr) return;
  void* preview = preview_;
  preview_ = nullptr;
  // The host's item is a child of this one; the host deletes it here, before
  // QQuickItem's destructor would.
  if (const auto& host = table(); host.camera_preview_release != nullptr) {
    host.camera_preview_release(host.context, preview);
  }
}

void registerCameraPreviewComponent() {
  static const bool once = [] {
    runtime::QtReactHost::addComponentDescriptorProvider(
        kComponent,
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::MarathonCameraPreviewComponentDescriptor>());
    qmlRegisterType<CameraPreviewHost>("Rnqnx.CameraPreview", 1, 0, "CameraPreviewHost");
    return true;
  }();
  (void)once;
}

void registerCameraPreviewView(views::QtQuickItemFactory& factory) {
  factory.registerType(QString::fromLatin1(kComponent), QByteArray(kPreviewSource));
}

void mapCameraPreviewView(fabric::ShadowViewMutationAdapter& adapter) {
  adapter.mapComponent(QString::fromLatin1(kComponent), QString::fromLatin1(kComponent));
}

}  // namespace rnqnx::embedhost
