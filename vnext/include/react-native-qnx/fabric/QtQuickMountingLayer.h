#pragma once

#ifndef RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
#define RNQNX_ENABLE_ACCESSIBILITY_BRIDGE 0
#endif

#ifndef RNQNX_ENABLE_TEXT_INPUT_CONTRACT
#define RNQNX_ENABLE_TEXT_INPUT_CONTRACT 0
#endif

#include "react-native-qnx/fabric/QtTextFont.h"

#include <QHash>
#include <QList>
#include <QSet>
#include <QSizeF>
#include <QString>

#include <cstdint>
#include <optional>

#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
#include "react-native-qnx/fabric/QtAccessibilityRoles.h"
#endif

QT_BEGIN_NAMESPACE
class QQuickItem;
QT_END_NAMESPACE

namespace rnqnx::views {
class QtBorderEdgesItem;
class QtQuickItemFactory;
}

namespace rnqnx::fabric {
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
class QtTextInputBridge;
#endif

/// Mirrors facebook::react::Tag.
/// Installed source: ReactCommon/react/renderer/core/ReactPrimitives.h:17
/// `using Tag = int32_t`.
using Tag = std::int32_t;

/// Mirrors the frame of facebook::react::LayoutMetrics.
/// Installed source: ReactCommon/react/renderer/core/LayoutMetrics.h:26
/// `Rect frame`, whose Rect is graphics/Rect.h:23-25 (`Point origin`,
/// `Size size`), with Point/Size fields typed as
/// graphics/platform/cxx/react/renderer/graphics/Float.h:18 `using Float =
/// float`. QNX uses the generic cxx graphics platform, so these are float and
/// widening to Qt's qreal is explicit at the call site.
struct LayoutFrame {
  float x{0.0F};
  float y{0.0F};
  float width{0.0F};
  float height{0.0F};
};

/// Mirrors facebook::yoga::Overflow (yoga/enums/Overflow.h), which React
/// Native reads as `yogaStyle.overflow()` (yoga/style/Style.h). Like
/// BaseViewProps::getClipsContentToBounds, every value but Visible clips the
/// view's children to its bounds.
enum class ViewOverflow : std::uint8_t {
  Visible,
  Hidden,
  Scroll,
};

/// Mirrors facebook::react::AccessibilityLiveRegion.
enum class LiveRegion : std::uint8_t { None, Polite, Assertive };

/// One edge of a View's border: its width and colour (0xAARRGGBB, zero when
/// React Native leaves the colour unset, which draws nothing).
struct ViewBorderSide {
  float width{0.0F};
  std::uint32_t color{0};
};

/// Every edge of a View's border, as React Native resolves them
/// (BaseViewProps::resolveBorderMetrics, BorderMetrics::borderWidths and
/// borderColors in components/view/primitives.h).
struct ViewBorderSides {
  ViewBorderSide top;
  ViewBorderSide right;
  ViewBorderSide bottom;
  ViewBorderSide left;
};

/// The visual props this platform applies, mirrored from
/// facebook::react::BaseViewProps so the mounting layer stays free of React
/// Native headers.
///
/// Installed sources: `components/view/BaseViewProps.h:46` (opacity), `:47`
/// (backgroundColor), `:50` (borderRadii), `:51` (borderColors), and
/// `components/view/primitives.h:233` (BorderRadii). Colours are 0xAARRGGBB,
/// which is what QColor::fromRgba takes.
struct ViewStyle {
  bool hasBackgroundColor{false};
  std::uint32_t backgroundColor{0};
  float opacity{1.0F};
  float borderRadius{0.0F};
  bool borderRadiusIsUniform{true};
  float topLeftRadius{0.0F};
  float topRightRadius{0.0F};
  float bottomRightRadius{0.0F};
  float bottomLeftRadius{0.0F};
  float borderWidth{0.0F};
  bool borderWidthIsUniform{true};
  bool hasBorderColor{false};
  std::uint32_t borderColor{0};
  bool borderColorIsUniform{true};
  /// Each edge's own width and colour. A generic View draws them edge by edge
  /// when the widths or the colours differ; the fields above stay the
  /// uniform path and the fallback for other item types.
  ViewBorderSides borderSides;
  float translateX{0.0F};
  float translateY{0.0F};
  float scale{1.0F};
  float rotation{0.0F};
  /// Whether a generic View clips its children. Empty leaves the item's clip
  /// as it is, for updates that do not carry the prop. Applied only to items
  /// created from the "View" QML type: ScrollView, TextInput and Modal items
  /// keep the clip their own QML sets. The clip is the item's rectangle; it
  /// does not follow rounded corners.
  std::optional<ViewOverflow> overflow;
  bool accessible{false};
  QString accessibilityLabel;
  QString accessibilityRole;
  QString accessibilityHint;
  QString accessibilityValue;
  bool accessibilityStateDisabled{false};
  bool accessibilityStateSelected{false};
  bool accessibilityStateChecked{false};
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  bool accessibilityStateCheckable{false};
  bool accessibilityStateMixed{false};
  /// AccessibilityState.busy. Qt Quick has no public setter for it; carried so
  /// the mapping is complete and documented rather than silently dropped.
  bool accessibilityStateBusy{false};
  std::optional<bool> accessibilityStateExpanded;
  /// React Native's `role` prop as its ARIA name; empty for Role::None.
  QString role;
  /// AccessibilityValue min/max/now, for range roles (adjustable, progressbar).
  std::optional<int> accessibilityValueMin;
  std::optional<int> accessibilityValueMax;
  std::optional<int> accessibilityValueNow;
  /// accessibilityElementsHidden, or importantForAccessibility "no" or
  /// "no-hide-descendants": this node is out of the tree.
  bool accessibilityHidden{false};
  /// accessibilityElementsHidden or importantForAccessibility
  /// "no-hide-descendants": every descendant is out of the tree too, as on
  /// iOS and Android. importantForAccessibility "no" hides the node only.
  bool accessibilityHidesDescendants{false};
  LiveRegion accessibilityLiveRegion{LiveRegion::None};
#endif
  /// False for partial updates (the native-driver animation path), which carry
  /// no accessibility props and must not clear the mounted ones.
  bool carriesAccessibility{true};
};

/// The text attributes this platform carries onto a text item. Mirrored from
/// facebook::react::TextAttributes. Font, alignment and line height are the
/// first text fragment's, because Qt Quick's `Text` styles the whole item; a
/// paragraph with mixed styles carries each fragment's font in `richText`.
struct TextStyle {
  QString text;
  /// The same content with per-fragment styling as Qt rich text. Used when a
  /// paragraph mixes styles, which Qt Quick's `Text` cannot express through its
  /// own font and colour properties.
  QString richText;
  /// The first fragment's font. The item is painted with makeQFont(font), the
  /// function the text layout manager measures with.
  TextFont font;
  bool hasColor{false};
  std::uint32_t color{0};
  /// True when the paragraph has more than one styled fragment.
  bool mixedStyles{false};
  /// React Native's `numberOfLines` (zero means no limit).
  int maximumNumberOfLines{0};
  /// Qt Quick `elide` value to use when `maximumNumberOfLines > 0`.
  int elideMode{1};
  /// Qt Quick `Text.horizontalAlignment` (AlignLeft 1, AlignRight 2,
  /// AlignHCenter 4, AlignJustify 8) from `textAlign`, or 0 to keep the item's
  /// implicit alignment, which follows the text direction.
  int horizontalAlignment{0};
  /// React Native's `lineHeight` in pixels, painted with Qt Quick's
  /// `Text.FixedHeight` line height mode. Zero keeps natural line heights.
  float lineHeight{0.0F};
};

/// The properties of an editable text field this platform can apply.
///
/// Qt Quick's `TextInput` has no placeholder of its own — that belongs to
/// QtQuick.Controls' `TextField` — so `placeholder` is deliberately absent
/// rather than faked. See `docs/component-support.md`.
struct TextInputStyle {
  QString text;
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  int mostRecentEventCount{0};
  int selectionStart{-1};
  int selectionEnd{-1};
#endif
  float fontSize{0.0F};
  bool hasColor{false};
  std::uint32_t color{0};
  bool hasPlaceholderTextColor{false};
  std::uint32_t placeholderTextColor{0};
  bool readOnly{false};
  bool secure{false};
  bool multiline{false};
  int maxLength{0};
  /// Qt::InputMethodHints and Qt::EnterKeyType from keyboardType,
  /// returnKeyType, secureTextEntry, autoCapitalize and autoCorrect
  /// (TextInputImeHints.h). An input method reads them through the field's
  /// Qt::ImHints and Qt::ImEnterKeyType queries.
  int inputMethodHints{0};
  int enterKeyType{0};
  QString placeholder;
  QString fontFamily;
  /// Padding plus border from Yoga's content insets: where the text starts
  /// inside the field.
  float insetLeft{0.0F};
  float insetTop{0.0F};
  float insetRight{0.0F};
  float insetBottom{0.0F};
};

/// The properties of an activity indicator this platform can apply.
struct ActivityIndicatorStyle {
  bool animating{true};
  bool hidesWhenStopped{true};
  bool hasColor{false};
  std::uint32_t color{0};
  QString size;
};

/// The properties of a switch this platform can apply.
struct SwitchStyle {
  bool value{false};
  bool disabled{false};
  bool hasTrackOnColor{false};
  bool hasTrackOffColor{false};
  bool hasThumbColor{false};
  std::uint32_t trackOnColor{0};
  std::uint32_t trackOffColor{0};
  std::uint32_t thumbColor{0};
};

enum class MountError : std::uint8_t {
  None,
  UnknownComponentType,
  DuplicateTag,
  UnknownTag,
  UnknownParent,
  NotAChildOfParent,
  IndexOutOfRange,
  ItemCreationFailed,
  UnsupportedTextInput,
  UnsupportedAccessibility,
};

const char* describe(MountError error);

/// Applies Fabric mount operations to a Qt Quick item tree.
///
/// The operation set is the platform half of the mounting layer. It matches
/// facebook::react::ShadowViewMutation::Type
/// (ReactCommon/react/renderer/mounting/ShadowViewMutation.h:84) one-to-one:
/// Create, Delete, Insert, Remove, Update. The adapter that translates a
/// ShadowViewMutation::List into these calls is a separate translation unit and
/// is not written yet, because the installed React Native headers require folly
/// and glog, which this repository does not vendor. See
/// docs/handoff/NEXT_ACTIONS.md.
///
/// Layout is applied here and only here: Yoga is the layout authority and items
/// are absolutely positioned leaves (ADR-0001). Nothing in this class consults a
/// Qt layout or anchor.
///
/// Every item created through this class is owned by it. Items are constructed
/// unparented — React Native always emits Create before Insert — and a Delete
/// that arrives while the item is still mounted detaches it first rather than
/// leaving a dangling visual child.
class QtQuickMountingLayer {
 public:
  /// \a rootItem is borrowed, never owned, and must outlive this object.
  QtQuickMountingLayer(
      views::QtQuickItemFactory& factory,
      QQuickItem& rootItem,
      Tag rootTag);
  ~QtQuickMountingLayer();

  QtQuickMountingLayer(const QtQuickMountingLayer&) = delete;
  QtQuickMountingLayer& operator=(const QtQuickMountingLayer&) = delete;
  QtQuickMountingLayer(QtQuickMountingLayer&&) = delete;
  QtQuickMountingLayer& operator=(QtQuickMountingLayer&&) = delete;

  /// The item mounted roots are parented to, as given to the constructor.
  QQuickItem& rootItem() const noexcept { return rootItem_; }

  MountError create(Tag tag, const QString& componentName);
  MountError insert(Tag parentTag, Tag childTag, int index);
  MountError remove(Tag parentTag, Tag childTag, int index);
  MountError destroy(Tag tag);
  MountError updateLayout(Tag tag, const LayoutFrame& frame);

  /// Applies visual props. Qt Quick's Rectangle carries a single `radius`, so a
  /// per-corner radius collapses to the uniform value; anything React Native
  /// expresses that Rectangle cannot is an honest gap in
  /// docs/component-support.md rather than a silent approximation.
  MountError updateStyle(Tag tag, const ViewStyle& style);

  /// Sets the string a text item displays. Qt Quick's `Text` exposes `text` as
  /// a QML property, so this goes through the metaobject like the other visual
  /// props; a component whose QML source has no `text` property is unaffected.
  MountError updateText(Tag tag, const TextStyle& style);

  /// Applies editable-field properties. The item must expose Qt Quick's
  /// `TextInput` surface; a plain Item silently ignores the unknown properties,
  /// so the mapping is what keeps this honest rather than a type check.
  MountError updateTextInput(Tag tag, const TextInputStyle& style);
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  QtTextInputBridge* textInputBridge(Tag tag);
  MountError setTextAndSelection(Tag tag, int eventCount, const std::optional<QString>& text,
                                 int start, int end);
#endif

  /// Gives a mounted text field active focus.
  MountError focusTextInput(Tag tag);

  /// Removes active focus from a mounted text field.
  MountError blurTextInput(Tag tag);

  /// Applies activity-indicator properties. The QML item exposes `color`,
  /// `animating`, `hidesWhenStopped`, and `size`.
  MountError updateActivityIndicator(Tag tag, const ActivityIndicatorStyle& style);

  /// Applies switch properties. The QML item exposes `value`, `disabled`,
  /// `onTintColor`, `thumbTintColor`, and `tintColor`.
  MountError updateSwitch(Tag tag, const SwitchStyle& style);

  /// Points an image item at a source URI. `file:` and `http(s):` are fetched by
  /// Qt; `data:` URIs are decoded by this platform and served back through its
  /// image provider, because Qt Quick's `Image` does not read them.
  MountError updateImageSource(Tag tag, const QString& uri);

  /// Sets Qt Quick's `Image.fillMode` (Stretch=0, PreserveAspectFit=1,
  /// PreserveAspectCrop=2) from React Native's `resizeMode`.
  MountError updateImageFillMode(Tag tag, int fillMode);

  /// Points the loading-indicator image at a source URI. This is shown while
  /// the primary source is still loading.
  MountError updateImageLoadingSource(Tag tag, const QString& uri);

  /// Scrolls a mounted `Flickable` to an absolute `(x, y)` offset. `animated`
  /// is accepted but currently ignored — QML content position is set directly.
  MountError scrollTo(Tag tag, double x, double y, bool /*animated*/);

  /// Scrolls a mounted `Flickable` to the bottom (or right, if `horizontal`) of
  /// its content. `animated` is accepted but ignored.
  MountError scrollToEnd(Tag tag, bool /*animated*/, bool horizontal);

  /// Recomputes a scrollable item's content size from its mounted children.
  /// Qt's `Flickable` will not scroll past `contentWidth`/`contentHeight`, and
  /// unlike React Native it does not infer them from its children.
  MountError updateScrollContentSize(Tag tag);

  /// The Fabric children of a scroll view's content container, in index order:
  /// the views `maintainVisibleContentPosition` counts. React Native's
  /// ScrollView has one child, its content container; empty when the tag is
  /// not a mounted scrollable or has no container yet.
  QList<QQuickItem*> scrollContentChildren(Tag tag) const;

  /// Marks a mounted tag as a window-level overlay (React Native's Modal).
  /// Its item is drawn on the surface root, above every other view and outside
  /// any ancestor's clip, and fills the root. A zero-size placeholder keeps its
  /// slot in the Fabric parent, so sibling indices stay what React expects.
  MountError markOverlay(Tag tag);
  bool isOverlay(Tag tag) const;
  /// Size of the surface root item, which overlays fill.
  QSizeF rootSize() const;

  /// Borrowed; nullptr when the tag is not mounted.
  QQuickItem* itemForTag(Tag tag) const;
  /// True for an item this layer mounted for a tag, and for a surface root.
  /// False for the items a view's QML type creates inside itself.
  bool isMounted(const QQuickItem* item) const;
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  bool isGenericView(Tag tag) const;
  /// React Native's sendAccessibilityEvent for a mounted tag ("focus",
  /// "windowStateChange"); see QtAccessibilityEvents.h.
  MountError sendAccessibilityEvent(Tag tag, const QString& eventType);
#endif

  /// Registers the root item of another surface, such as the LogBox surface a
  /// development build shows over the app. Like the constructor's root it is
  /// borrowed: never deleted, sized but not moved by Yoga. Returns
  /// MountError::None, or DuplicateTag when `rootTag` is already in use.
  MountError addRoot(QQuickItem& item, Tag rootTag);

  /// Number of tags currently known, including the root.
  int mountedCount() const;

  /// Detail for the most recent failure, empty after a success.
  QString lastError() const;

 private:
  struct MountedItem {
    QQuickItem* item{nullptr};
    bool owned{false};
    /// Created from the "View" QML type, so React Native's overflow decides
    /// its clip (and, with the accessibility bridge, its Qt Accessible values).
    bool genericView{false};
    /// The QML type declares `borderWidth` and draws a uniform border with its
    /// own Rectangle (View, TextInput). Such an item takes the per-edge path
    /// when its edges differ.
    bool drawsBorder{false};
    /// The per-edge border drawn over an item whose border edges differ. Null
    /// on the uniform path. A child of `item`, which owns it.
    views::QtBorderEdgesItem* borderEdges{nullptr};
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
    /// Set for the QML types that carry semantics (QtAccessibilityRoles.h).
    std::optional<AccessibilityHost> accessibilityHost{};
#endif
  };

  QList<QQuickItem*> mountedChildren(QQuickItem* parent) const;
  /// Creates, updates or deletes the per-edge border item of a generic View.
  void applyBorderEdges(MountedItem& mounted, const ViewStyle& style, bool perEdge);
  MountError failWith(MountError error, const QString& detail);

  views::QtQuickItemFactory& factory_;
  QQuickItem& rootItem_;
  Tag rootTag_;
  /// Every borrowed surface root: rootItem_ plus any added with addRoot().
  QSet<const QQuickItem*> roots_;
  QHash<Tag, MountedItem> items_;
  // Non-owning membership index, kept in step with the tag registry.
  QSet<QQuickItem*> mountedPointers_;
  // Overlay tag -> placeholder item that holds its index in the Fabric parent.
  QHash<Tag, QQuickItem*> overlayPlaceholders_;
  // Overlay items live on the root but are not Fabric children of it.
  QSet<QQuickItem*> overlayItems_;
  QString lastError_;
};

}  // namespace rnqnx::fabric
