// SPDX-License-Identifier: MIT
#pragma once

#include <QList>
#include <QPointer>

#include <optional>

class QQuickItem;

namespace rnqnx::fabric {

/// The first visible content child of a scroll view before a mount
/// transaction, and where it and the scroll offset were.
struct ContentPositionAnchor {
  QPointer<QQuickItem> child;
  double childPosition{0};
  double offset{0};
};

/// React Native's `maintainVisibleContentPosition`, as iOS implements it: the
/// anchor is the first child at index `minIndexForVisible` or later whose
/// leading edge is at or past the scroll offset (or the last child).
/// `children` are the content container's Fabric children in index order.
std::optional<ContentPositionAnchor> findContentPositionAnchor(
    QQuickItem& flickable, const QList<QQuickItem*>& children, int minIndexForVisible, bool horizontal);

/// After the transaction: move the scroll offset by however far the anchor
/// moved, so it stays at the same place on screen. With
/// `autoscrollToTopThreshold`, an offset that was within the threshold of the
/// start scrolls to the start instead.
void restoreContentPosition(QQuickItem& flickable, const ContentPositionAnchor& anchor, bool horizontal,
                            std::optional<int> autoscrollToTopThreshold);

/// Sets the scroll offset along both axes, clamped to the content. Returns
/// whether the content was large enough to reach `(x, y)` unclamped.
bool setClampedContentOffset(QQuickItem& flickable, double x, double y);

}  // namespace rnqnx::fabric
