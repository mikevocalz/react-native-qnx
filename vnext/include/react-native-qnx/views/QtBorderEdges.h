// SPDX-License-Identifier: MIT
#pragma once

#include <QColor>
#include <QPainterPath>
#include <QSizeF>

#include <array>
#include <cstdint>

QT_BEGIN_NAMESPACE
class QPainter;
QT_END_NAMESPACE

namespace rnqnx::views {

/// The four edges of a box, in the order CSS lists them.
enum class BorderEdge : std::uint8_t { Top, Right, Bottom, Left };

/// One edge of a border. A zero width or a transparent colour draws nothing.
struct BorderSide {
  qreal width{0.0};
  QColor color{Qt::transparent};

  bool draws() const { return width > 0.0 && color.alpha() > 0; }
  bool operator==(const BorderSide&) const = default;
};

/// A border whose edges may differ in width and colour, with circular corner
/// radii. Qt Quick's Rectangle has one width and one colour, so this is what
/// a React Native View with, say, only `borderTopWidth` and `borderLeftWidth`
/// needs instead.
struct BorderEdges {
  /// Indexed by BorderEdge.
  std::array<BorderSide, 4> sides{};
  /// Outer radii: top-left, top-right, bottom-right, bottom-left.
  std::array<qreal, 4> radii{};

  const BorderSide& side(BorderEdge edge) const {
    return sides[static_cast<std::size_t>(edge)];
  }
  bool operator==(const BorderEdges&) const = default;
};

/// The area `edge` covers in a box of `size`: the ring between the outer
/// rounded rectangle and the inner one (inset by each edge's width), cut at
/// each corner along the line from the outer corner through the inner corner,
/// as CSS does. Empty when the edge's width is zero.
QPainterPath borderEdgePath(const BorderEdges& border, const QSizeF& size, BorderEdge edge);

/// Fills every edge that draws with its own colour. The painter's render hints
/// (antialiasing) are left to the caller.
void paintBorderEdges(QPainter& painter, const BorderEdges& border, const QSizeF& size);

}  // namespace rnqnx::views
