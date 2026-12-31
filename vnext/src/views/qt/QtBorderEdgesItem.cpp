// SPDX-License-Identifier: MIT
#include "react-native-qnx/views/QtBorderEdgesItem.h"

#include <QPainter>

namespace rnqnx::views {

QtBorderEdgesItem::QtBorderEdgesItem(QQuickItem& owner) : QQuickPaintedItem(&owner) {
  setObjectName(QString::fromLatin1(kObjectName));
  setProperty("rnqnxInputTransparent", true);
  setAntialiasing(true);
  followOwnerSize();
  connect(&owner, &QQuickItem::widthChanged, this, [this] { followOwnerSize(); });
  connect(&owner, &QQuickItem::heightChanged, this, [this] { followOwnerSize(); });
}

void QtBorderEdgesItem::setBorder(const BorderEdges& border) {
  if (border == border_) {
    return;
  }
  border_ = border;
  update();
}

void QtBorderEdgesItem::paint(QPainter* painter) {
  painter->setRenderHint(QPainter::Antialiasing, antialiasing());
  paintBorderEdges(*painter, border_, size());
}

void QtBorderEdgesItem::followOwnerSize() {
  if (auto* owner = parentItem()) {
    setSize(owner->size());
    update();
  }
}

}  // namespace rnqnx::views
