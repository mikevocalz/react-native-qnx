#include "support/NitroTestPreviewView.hpp"

#include <NitroModules/RawPropsCompat.hpp>

#include <QSGSimpleRectNode>

#include <algorithm>

namespace rnqnx::nitro_view_test {

extern const char HybridPreviewViewComponentName[] = "camera.PreviewView";

// Mirrors the generated Props constructor, including its Android-only dynamic
// props step, which compiles away here as it does on iOS.
HybridPreviewViewProps::HybridPreviewViewProps(const react::PropsParserContext& context,
                                               const HybridPreviewViewProps& sourceProps,
                                               const react::RawProps& rawProps)
    : react::ViewProps(context, sourceProps, rawProps, filterObjectKeys),
      resizeMode(margelo::nitro::ReactProp<std::optional<PreviewResizeMode>>::fromRawValue(
          "PreviewView", "resizeMode", rawProps, sourceProps.resizeMode)) {
#ifdef ANDROID
  margelo::nitro::RawPropsCompat::initializeDynamicProps(*this, sourceProps, rawProps, filterObjectKeys);
#endif
}

bool HybridPreviewViewProps::filterObjectKeys(const std::string& propName) {
  switch (margelo::nitro::hashString(propName)) {
    case margelo::nitro::hashString("resizeMode"): return true;
    default: return false;
  }
}

TestPreviewItem::TestPreviewItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents, true);
}

void TestPreviewItem::setResizeMode(std::optional<PreviewResizeMode> mode) {
  ++appliedCount_;
  if (mode == resizeMode_) return;
  resizeMode_ = mode;
  update();
}

QRectF TestPreviewItem::contentRect() const {
  const QRectF bounds = boundingRect();
  if (resizeMode_.value_or(PreviewResizeMode::COVER) == PreviewResizeMode::COVER) {
    // A square scaled to cover the item, clipped to the item's bounds.
    return bounds;
  }
  const qreal side = std::min(bounds.width(), bounds.height());
  return QRectF(bounds.center().x() - side / 2, bounds.center().y() - side / 2, side, side);
}

QSGNode* TestPreviewItem::updatePaintNode(QSGNode* old, UpdatePaintNodeData* /*data*/) {
  auto* node = static_cast<QSGSimpleRectNode*>(old);
  if (node == nullptr) node = new QSGSimpleRectNode(QRectF(), QColor::fromRgb(kContentColor));
  node->setRect(contentRect());
  return node;
}

void TestPreviewItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  update();
}

void applyPreviewProps(TestPreviewItem& item, const HybridPreviewViewProps& props) {
  // A prop that was never set has no value to get().
  item.setResizeMode(props.resizeMode.isProvided() ? props.resizeMode.get() : std::nullopt);
}

}  // namespace rnqnx::nitro_view_test
