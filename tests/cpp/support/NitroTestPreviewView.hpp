#pragma once

// A camera.PreviewView-shaped Nitro HybridView for the host test, written the
// way nitrogen generates the shared C++ of a HybridView
// (nitrogen/lib/views/CppHybridViewComponent.js @ 1.0.0-nightly.145): Props
// derive from react::ViewProps and hold nitro::ReactProp fields, the state is
// nitro::ViewPropsHolderState, and the descriptor is
// nitro::ViewComponentDescriptor. Only `resizeMode` is modelled. The item is a
// solid colour rectangle with a 1:1 content aspect laid out by resizeMode; it
// shows no camera frames. Test-only: nothing here ships in a library.

#include <NitroModules/JSIConverter.hpp>
#include <NitroModules/NitroHash.hpp>
#include <NitroModules/ReactProp.hpp>
#include <NitroModules/ViewComponentDescriptor.hpp>
#include <NitroModules/ViewPropsHolderState.hpp>
#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ViewProps.h>

#include <QColor>
#include <QQuickItem>
#include <QRectF>

#include <optional>
#include <stdexcept>
#include <string>

namespace rnqnx::nitro_view_test {

/// VisionCamera's PreviewResizeMode ('cover' | 'contain').
enum class PreviewResizeMode { COVER, CONTAIN };

}  // namespace rnqnx::nitro_view_test

namespace margelo::nitro {

// The converter nitrogen emits for a string-literal union (CppEnum.js).
template <>
struct JSIConverter<rnqnx::nitro_view_test::PreviewResizeMode> final {
  using Mode = rnqnx::nitro_view_test::PreviewResizeMode;
  static inline Mode fromJSI(jsi::Runtime& runtime, const jsi::Value& arg) {
    const std::string value = JSIConverter<std::string>::fromJSI(runtime, arg);
    switch (hashString(value.c_str(), value.size())) {
      case hashString("cover"): return Mode::COVER;
      case hashString("contain"): return Mode::CONTAIN;
      default: [[unlikely]]
        throw std::invalid_argument("Cannot convert \"" + value + "\" to enum PreviewResizeMode - invalid value!");
    }
  }
  static inline jsi::Value toJSI(jsi::Runtime& runtime, Mode arg) {
    switch (arg) {
      case Mode::COVER: return JSIConverter<std::string>::toJSI(runtime, "cover");
      case Mode::CONTAIN: return JSIConverter<std::string>::toJSI(runtime, "contain");
    }
    throw std::invalid_argument("Cannot convert PreviewResizeMode to JS - invalid value!");
  }
  static inline bool canConvert(jsi::Runtime& runtime, const jsi::Value& value) {
    if (!value.isString()) return false;
    const std::string text = JSIConverter<std::string>::fromJSI(runtime, value);
    switch (hashString(text.c_str(), text.size())) {
      case hashString("cover"):
      case hashString("contain"): return true;
      default: return false;
    }
  }
};

}  // namespace margelo::nitro

namespace rnqnx::nitro_view_test {

// Fully qualified: rnqnx has its own `nitro` namespace.
namespace react = facebook::react;

/// "camera.PreviewView", the name VisionCamera's JS passes to getHostComponent.
extern const char HybridPreviewViewComponentName[];

class HybridPreviewViewProps final : public react::ViewProps {
 public:
  HybridPreviewViewProps() = default;
  HybridPreviewViewProps(const react::PropsParserContext& context, const HybridPreviewViewProps& sourceProps,
                         const react::RawProps& rawProps);

  margelo::nitro::ReactProp<std::optional<PreviewResizeMode>> resizeMode;

  [[nodiscard]] bool hasSameProps(const HybridPreviewViewProps& other) const noexcept {
    return resizeMode.hasSameValue(other.resizeMode);
  }
  [[nodiscard]] bool hasAnyProvidedProps() const noexcept { return resizeMode.isProvided(); }

 private:
  static bool filterObjectKeys(const std::string& propName);
};

using HybridPreviewViewState = margelo::nitro::ViewPropsHolderState<HybridPreviewViewProps>;
using HybridPreviewViewShadowNode =
    react::ConcreteViewShadowNode<HybridPreviewViewComponentName, HybridPreviewViewProps, react::ViewEventEmitter,
                                  HybridPreviewViewState>;
using HybridPreviewViewComponentDescriptor = margelo::nitro::ViewComponentDescriptor<HybridPreviewViewShadowNode>;

/// Paints a solid rectangle with a 1:1 content aspect: `cover` fills the item,
/// `contain` centres the largest square that fits. No resizeMode means cover,
/// VisionCamera's default.
class TestPreviewItem final : public QQuickItem {
 public:
  static constexpr QRgb kContentColor = 0xff2e7d32;

  explicit TestPreviewItem(QQuickItem* parent);

  void setResizeMode(std::optional<PreviewResizeMode> mode);
  [[nodiscard]] std::optional<PreviewResizeMode> resizeMode() const { return resizeMode_; }
  [[nodiscard]] QRectF contentRect() const;
  /// How many props snapshots reached the item.
  [[nodiscard]] int appliedCount() const { return appliedCount_; }

 protected:
  QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

 private:
  std::optional<PreviewResizeMode> resizeMode_;
  int appliedCount_ = 0;
};

/// The NitroHybridView apply callback: copies the provided prop to the item.
void applyPreviewProps(TestPreviewItem& item, const HybridPreviewViewProps& props);

}  // namespace rnqnx::nitro_view_test
