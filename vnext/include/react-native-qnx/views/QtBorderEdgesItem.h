// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/views/QtBorderEdges.h"

#include <QQuickPaintedItem>

namespace rnqnx::views {

/// Draws a border whose edges differ in width or colour over a View's
/// background. It covers its owner, follows the owner's size, and takes no
/// input: a press on it belongs to the owner, so the touch dispatcher looks
/// through it (`rnqnxInputTransparent`). The owner deletes it with itself.
class QtBorderEdgesItem final : public QQuickPaintedItem {
 public:
  /// objectName of every instance, for tests and the Qt Quick inspector.
  static constexpr const char* kObjectName = "rnqnxBorderEdges";

  explicit QtBorderEdgesItem(QQuickItem& owner);

  void setBorder(const BorderEdges& border);
  const BorderEdges& border() const { return border_; }

  void paint(QPainter* painter) override;

 private:
  void followOwnerSize();

  BorderEdges border_;
};

}  // namespace rnqnx::views
