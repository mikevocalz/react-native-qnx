// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtScrollContentPosition.h"

#include <QQuickItem>

#include <algorithm>
#include <cmath>

namespace rnqnx::fabric {

namespace {
constexpr double kEpsilon = 0.5;

const char* offsetProperty(bool horizontal) { return horizontal ? "contentX" : "contentY"; }

double leadingEdge(QQuickItem& flickable, QQuickItem& child, bool horizontal) {
  auto* content = flickable.property("contentItem").value<QQuickItem*>();
  const QPointF origin = content != nullptr ? child.mapToItem(content, QPointF(0, 0)) : child.position();
  return horizontal ? origin.x() : origin.y();
}
}  // namespace

std::optional<ContentPositionAnchor> findContentPositionAnchor(
    QQuickItem& flickable, const QList<QQuickItem*>& children, int minIndexForVisible, bool horizontal) {
  const double offset = flickable.property(offsetProperty(horizontal)).toDouble();
  const int count = static_cast<int>(children.size());
  for (int i = std::max(0, minIndexForVisible); i < count; ++i) {
    QQuickItem* child = children.at(i);
    const double edge = leadingEdge(flickable, *child, horizontal);
    if (edge >= offset || i == count - 1) {
      return ContentPositionAnchor{child, edge, offset};
    }
  }
  return std::nullopt;
}

void restoreContentPosition(QQuickItem& flickable, const ContentPositionAnchor& anchor, bool horizontal,
                            std::optional<int> autoscrollToTopThreshold) {
  if (anchor.child.isNull()) return;
  const double delta = leadingEdge(flickable, *anchor.child, horizontal) - anchor.childPosition;
  double target = anchor.offset;
  if (std::abs(delta) > kEpsilon) target += delta;
  if (autoscrollToTopThreshold && anchor.offset <= *autoscrollToTopThreshold) target = 0;
  const double current = flickable.property(offsetProperty(horizontal)).toDouble();
  if (std::abs(target - current) <= kEpsilon) return;
  const double x = horizontal ? target : flickable.property("contentX").toDouble();
  const double y = horizontal ? flickable.property("contentY").toDouble() : target;
  setClampedContentOffset(flickable, x, y);
}

bool setClampedContentOffset(QQuickItem& flickable, double x, double y) {
  const double maxX = std::max(0.0, flickable.property("contentWidth").toDouble() - flickable.width());
  const double maxY = std::max(0.0, flickable.property("contentHeight").toDouble() - flickable.height());
  const double clampedX = std::clamp(x, 0.0, maxX);
  const double clampedY = std::clamp(y, 0.0, maxY);
  flickable.setProperty("contentX", clampedX);
  flickable.setProperty("contentY", clampedY);
  return std::abs(clampedX - x) <= kEpsilon && std::abs(clampedY - y) <= kEpsilon;
}

}  // namespace rnqnx::fabric
