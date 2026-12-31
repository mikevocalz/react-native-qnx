// SPDX-License-Identifier: MIT
#include "react-native-qnx/views/QtBorderEdges.h"

#include <QPainter>
#include <QPolygonF>
#include <QRectF>

#include <algorithm>
#include <limits>

namespace rnqnx::views {
namespace {

// Corner order shared by the radii and the helpers below.
enum Corner : std::size_t { TopLeft, TopRight, BottomRight, BottomLeft };

using CornerRadii = std::array<QSizeF, 4>;

qreal widthOf(const BorderEdges& border, BorderEdge edge) {
  return std::max<qreal>(0.0, border.side(edge).width);
}

// A rectangle with an elliptical radius per corner. A corner whose radius is
// empty on either axis is square.
QPainterPath roundedRect(const QRectF& rect, const CornerRadii& radii) {
  QPainterPath path;
  const auto& tl = radii[TopLeft];
  const auto& tr = radii[TopRight];
  const auto& br = radii[BottomRight];
  const auto& bl = radii[BottomLeft];
  if (tl.isEmpty() && tr.isEmpty() && br.isEmpty() && bl.isEmpty()) {
    path.addRect(rect);
    return path;
  }
  // Qt's arcTo angles are counter-clockwise from three o'clock; a negative
  // sweep walks the outline clockwise on screen.
  path.moveTo(rect.left() + (tl.isEmpty() ? 0.0 : tl.width()), rect.top());
  if (tr.isEmpty()) {
    path.lineTo(rect.topRight());
  } else {
    path.arcTo(QRectF(rect.right() - 2 * tr.width(), rect.top(), 2 * tr.width(), 2 * tr.height()), 90, -90);
  }
  if (br.isEmpty()) {
    path.lineTo(rect.bottomRight());
  } else {
    path.arcTo(QRectF(rect.right() - 2 * br.width(), rect.bottom() - 2 * br.height(), 2 * br.width(),
                      2 * br.height()),
               0, -90);
  }
  if (bl.isEmpty()) {
    path.lineTo(rect.bottomLeft());
  } else {
    path.arcTo(QRectF(rect.left(), rect.bottom() - 2 * bl.height(), 2 * bl.width(), 2 * bl.height()), 270, -90);
  }
  if (tl.isEmpty()) {
    path.lineTo(rect.topLeft());
  } else {
    path.arcTo(QRectF(rect.left(), rect.top(), 2 * tl.width(), 2 * tl.height()), 180, -90);
  }
  path.closeSubpath();
  return path;
}

// The radii scaled down together until adjacent corners fit along each side,
// the rule CSS uses. React Native's ensureNoOverlap already does this for
// View props; this keeps the helper safe for any caller.
std::array<qreal, 4> clampedRadii(const BorderEdges& border, const QSizeF& size) {
  std::array<qreal, 4> radii{};
  for (std::size_t corner = 0; corner < 4; ++corner) {
    radii[corner] = std::max<qreal>(0.0, border.radii[corner]);
  }
  qreal scale = 1.0;
  const auto fit = [&scale](qreal side, qreal a, qreal b) {
    if (a + b > side) {
      scale = std::min(scale, side / (a + b));
    }
  };
  fit(size.width(), radii[TopLeft], radii[TopRight]);
  fit(size.width(), radii[BottomLeft], radii[BottomRight]);
  fit(size.height(), radii[TopLeft], radii[BottomLeft]);
  fit(size.height(), radii[TopRight], radii[BottomRight]);
  for (auto& radius : radii) {
    radius *= scale;
  }
  return radii;
}

// The outer outline minus the inner one. The inner radii shrink by the
// adjacent edge widths, as in CSS, so a thick edge keeps a sharper inner
// corner.
QPainterPath borderRing(const BorderEdges& border, const QSizeF& size) {
  const qreal top = widthOf(border, BorderEdge::Top);
  const qreal right = widthOf(border, BorderEdge::Right);
  const qreal bottom = widthOf(border, BorderEdge::Bottom);
  const qreal left = widthOf(border, BorderEdge::Left);
  const QRectF outer(QPointF(0, 0), size);

  const std::array<qreal, 4> radii = clampedRadii(border, size);
  CornerRadii outerRadii;
  for (std::size_t corner = 0; corner < 4; ++corner) {
    outerRadii[corner] = QSizeF(radii[corner], radii[corner]);
  }
  QPainterPath ring = roundedRect(outer, outerRadii);

  const QRectF inner = outer.adjusted(left, top, -right, -bottom);
  if (inner.width() <= 0 || inner.height() <= 0) {
    return ring;
  }
  const auto shrink = [](qreal radius, qreal by) { return std::max<qreal>(0.0, radius - by); };
  const CornerRadii innerRadii{
      QSizeF(shrink(outerRadii[TopLeft].width(), left), shrink(outerRadii[TopLeft].height(), top)),
      QSizeF(shrink(outerRadii[TopRight].width(), right), shrink(outerRadii[TopRight].height(), top)),
      QSizeF(shrink(outerRadii[BottomRight].width(), right), shrink(outerRadii[BottomRight].height(), bottom)),
      QSizeF(shrink(outerRadii[BottomLeft].width(), left), shrink(outerRadii[BottomLeft].height(), bottom)),
  };
  return ring.subtracted(roundedRect(inner, innerRadii));
}

// Where the line that splits two edges at `corner` ends. It starts at the
// outer corner, passes through the inner corner and runs on towards the
// middle of the box, so it also splits the part of a rounded corner that bows
// past the inner corner. It stops at the box's centre lines, so the four lines
// never cross.
QPointF splitPoint(const BorderEdges& border, const QSizeF& size, Corner corner) {
  const qreal top = widthOf(border, BorderEdge::Top);
  const qreal right = widthOf(border, BorderEdge::Right);
  const qreal bottom = widthOf(border, BorderEdge::Bottom);
  const qreal left = widthOf(border, BorderEdge::Left);
  const qreal w = size.width();
  const qreal h = size.height();
  const qreal midX = (w + left - right) / 2;
  const qreal midY = (h + top - bottom) / 2;

  QPointF outer;
  QPointF inner;
  switch (corner) {
    case TopLeft:
      outer = {0, 0};
      inner = {left, top};
      break;
    case TopRight:
      outer = {w, 0};
      inner = {w - right, top};
      break;
    case BottomRight:
      outer = {w, h};
      inner = {w - right, h - bottom};
      break;
    case BottomLeft:
      outer = {0, h};
      inner = {left, h - bottom};
      break;
  }

  // Walk on along the ray until it meets either centre line. Staying on the
  // ray keeps the split through the inner corner on boxes that are not
  // square. Without a radius the ring ends at the inner corner, so the split
  // stops there.
  QPointF point = inner;
  const QPointF direction = inner - outer;
  if (border.radii[corner] > 0 && (direction.x() != 0 || direction.y() != 0)) {
    qreal t = std::numeric_limits<qreal>::max();
    if (direction.x() != 0) {
      t = std::min(t, std::max<qreal>(0.0, (midX - inner.x()) / direction.x()));
    }
    if (direction.y() != 0) {
      t = std::min(t, std::max<qreal>(0.0, (midY - inner.y()) / direction.y()));
    }
    point = inner + direction * t;
  }
  return point;
}

QPolygonF edgeRegion(const BorderEdges& border, const QSizeF& size, BorderEdge edge) {
  const qreal w = size.width();
  const qreal h = size.height();
  const QPointF tl = splitPoint(border, size, TopLeft);
  const QPointF tr = splitPoint(border, size, TopRight);
  const QPointF br = splitPoint(border, size, BottomRight);
  const QPointF bl = splitPoint(border, size, BottomLeft);
  switch (edge) {
    case BorderEdge::Top:
      return QPolygonF({QPointF(0, 0), QPointF(w, 0), tr, tl});
    case BorderEdge::Right:
      return QPolygonF({QPointF(w, 0), QPointF(w, h), br, tr});
    case BorderEdge::Bottom:
      return QPolygonF({QPointF(w, h), QPointF(0, h), bl, br});
    case BorderEdge::Left:
      return QPolygonF({QPointF(0, h), QPointF(0, 0), tl, bl});
  }
  return {};
}

constexpr std::array<BorderEdge, 4> kEdges{BorderEdge::Top, BorderEdge::Right, BorderEdge::Bottom,
                                           BorderEdge::Left};

}  // namespace

QPainterPath borderEdgePath(const BorderEdges& border, const QSizeF& size, BorderEdge edge) {
  if (widthOf(border, edge) <= 0 || size.isEmpty()) {
    return {};
  }
  QPainterPath region;
  region.addPolygon(edgeRegion(border, size, edge));
  region.closeSubpath();
  return borderRing(border, size).intersected(region);
}

void paintBorderEdges(QPainter& painter, const BorderEdges& border, const QSizeF& size) {
  if (size.isEmpty()) {
    return;
  }
  // One colour for every edge that draws: fill the ring once, so antialiasing
  // leaves no seam on the corner splits. Edges of width zero add no area.
  const BorderSide* shared = nullptr;
  bool oneColour = true;
  for (const auto edge : kEdges) {
    const auto& side = border.side(edge);
    if (!side.draws()) {
      if (side.width > 0) {
        oneColour = false;  // a transparent edge must not be painted over
      }
      continue;
    }
    if (shared != nullptr && shared->color != side.color) {
      oneColour = false;
    }
    shared = &side;
  }
  if (shared == nullptr) {
    return;
  }
  if (oneColour) {
    painter.fillPath(borderRing(border, size), shared->color);
    return;
  }
  for (const auto edge : kEdges) {
    const auto& side = border.side(edge);
    if (side.draws()) {
      painter.fillPath(borderEdgePath(border, size, edge), side.color);
    }
  }
}

}  // namespace rnqnx::views
