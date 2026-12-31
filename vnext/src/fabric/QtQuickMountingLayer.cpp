#include "react-native-qnx/fabric/QtQuickMountingLayer.h"

#include "react-native-qnx/views/QtBorderEdgesItem.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
#include "react-native-qnx/fabric/QtTextInputBridge.h"
#endif

#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
#include "react-native-qnx/fabric/QtAccessibilityEvents.h"
#include "react-native-qnx/fabric/QtViewAccessibility.h"
#endif
#include "react-native-qnx/fabric/QtTextFont.h"

#include <QColor>
#include <QFont>
#include <QHash>
#include <QMetaObject>
#include <QMetaProperty>
#include <QUrl>

#include <algorithm>
#include <QList>
#include <QQuickItem>

namespace rnqnx::fabric {

const char* describe(MountError error) {
  switch (error) {
    case MountError::None:
      return "None";
    case MountError::UnknownComponentType:
      return "UnknownComponentType";
    case MountError::DuplicateTag:
      return "DuplicateTag";
    case MountError::UnknownTag:
      return "UnknownTag";
    case MountError::UnknownParent:
      return "UnknownParent";
    case MountError::NotAChildOfParent:
      return "NotAChildOfParent";
    case MountError::IndexOutOfRange:
      return "IndexOutOfRange";
    case MountError::UnsupportedAccessibility:
      return "unsupported-accessibility";
    case MountError::UnsupportedTextInput:
      return "unsupported-text-input";
    case MountError::ItemCreationFailed:
      return "ItemCreationFailed";
  }
  return "Unknown";
}

QtQuickMountingLayer::QtQuickMountingLayer(
    views::QtQuickItemFactory& factory,
    QQuickItem& rootItem,
    Tag rootTag)
    : factory_(factory), rootItem_(rootItem), rootTag_(rootTag) {
  items_.insert(rootTag_, MountedItem{&rootItem_, false});
  mountedPointers_.insert(&rootItem_);
  roots_.insert(&rootItem_);
}

MountError QtQuickMountingLayer::addRoot(QQuickItem& item, Tag rootTag) {
  if (items_.contains(rootTag)) {
    return failWith(
        MountError::DuplicateTag,
        QStringLiteral("Tag %1 is already mounted").arg(rootTag));
  }
  items_.insert(rootTag, MountedItem{&item, false});
  mountedPointers_.insert(&item);
  roots_.insert(&item);
  lastError_.clear();
  return MountError::None;
}

QtQuickMountingLayer::~QtQuickMountingLayer() {
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  // Close every callback before changing any item's focus or deleting a tree.
  // A destructor must not admit reentrant user mutation of the owned registry.
  for (const auto& mounted : std::as_const(items_)) {
    if (mounted.owned) {
      if (auto* bridge = mounted.item->findChild<QtTextInputBridge*>(QString(), Qt::FindDirectChildrenOnly)) bridge->setEmitter({});
    }
  }
  for (const auto& mounted : std::as_const(items_)) {
    if (mounted.owned) {
      if (auto* bridge = mounted.item->findChild<QtTextInputBridge*>(QString(), Qt::FindDirectChildrenOnly)) bridge->invalidate();
    }
  }
#endif
  // Overlay placeholders have no QObject parent either; one left attached to
  // the borrowed root would outlive the layer as a stray child.
  for (QQuickItem* placeholder : std::as_const(overlayPlaceholders_)) {
    placeholder->setParentItem(nullptr);
    delete placeholder;
  }
  overlayPlaceholders_.clear();
  overlayItems_.clear();
  // Items are owned individually rather than through QObject parentage, so a
  // surviving tree is torn down one item at a time. QQuickItem's destructor
  // detaches any remaining visual children, so order does not matter.
  for (const auto& mounted : std::as_const(items_)) {
    if (mounted.owned) {
      delete mounted.item;
    }
  }
}

QString QtQuickMountingLayer::lastError() const {
  return lastError_;
}

int QtQuickMountingLayer::mountedCount() const {
  return static_cast<int>(items_.size());
}

QQuickItem* QtQuickMountingLayer::itemForTag(Tag tag) const {
  return items_.value(tag, MountedItem{}).item;
}

bool QtQuickMountingLayer::isMounted(const QQuickItem* item) const {
  // QSet<QQuickItem*> is keyed on the non-const pointer; the lookup only
  // compares addresses.
  return mountedPointers_.contains(const_cast<QQuickItem*>(item));
}

#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
bool QtQuickMountingLayer::isGenericView(Tag tag) const {
  const auto mounted = items_.constFind(tag);
  return mounted != items_.constEnd() && mounted->owned && mounted->genericView;
}

MountError QtQuickMountingLayer::sendAccessibilityEvent(Tag tag, const QString& eventType) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd() || !mounted->owned) {
    return failWith(MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }
  QString error;
  if (!rnqnx::fabric::sendAccessibilityEvent(*mounted->item, eventType, error)) {
    return failWith(MountError::UnsupportedAccessibility, error);
  }
  lastError_.clear();
  return MountError::None;
}
#endif

MountError QtQuickMountingLayer::failWith(
    MountError error,
    const QString& detail) {
  lastError_ = detail;
  return error;
}

MountError QtQuickMountingLayer::create(
    Tag tag,
    const QString& componentName) {
  if (items_.contains(tag)) {
    return failWith(
        MountError::DuplicateTag,
        QStringLiteral("Tag %1 is already mounted").arg(tag));
  }

  QQuickItem* item = factory_.create(componentName, nullptr);
  if (item == nullptr) {
    const QString detail = factory_.lastError();
    return failWith(
        factory_.isCompiled(componentName) ? MountError::ItemCreationFailed
                                           : MountError::UnknownComponentType,
        detail);
  }

  MountedItem mounted{item, true};
  mounted.genericView = componentName == QStringLiteral("View");
  mounted.drawsBorder = item->metaObject()->indexOfProperty("borderWidth") >= 0;
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  mounted.accessibilityHost = accessibilityHostFor(componentName);
#endif
  items_.insert(tag, mounted);
  mountedPointers_.insert(item);
  lastError_.clear();
  return MountError::None;
}

QList<QQuickItem*> QtQuickMountingLayer::mountedChildren(QQuickItem* parent) const {
  QList<QQuickItem*> children;
  for (auto* child : parent->childItems()) {
    if (mountedPointers_.contains(child) && !overlayItems_.contains(child)) {
      children.append(child);
    }
  }
  return children;
}

MountError QtQuickMountingLayer::insert(
    Tag parentTag,
    Tag childTag,
    int index) {
  const auto parent = items_.constFind(parentTag);
  if (parent == items_.constEnd()) {
    return failWith(
        MountError::UnknownParent,
        QStringLiteral("Parent tag %1 is not mounted").arg(parentTag));
  }

  const auto child = items_.constFind(childTag);
  if (child == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag,
        QStringLiteral("Child tag %1 is not mounted").arg(childTag));
  }

  // A Flickable scrolls its `contentItem`, not itself, so children mounted
  // directly on it would never move. Any item exposing a `contentItem` gets its
  // children there; a plain Item has no such property and is unaffected.
  QQuickItem* parentItem = parent->item;
  if (auto* content = parentItem->property("contentItem").value<QQuickItem*>()) {
    parentItem = content;
  }

  // Fabric indices exclude QML-owned backgrounds and other decorations.
  const QList<QQuickItem*> children = mountedChildren(parentItem);
  const int childCount = static_cast<int>(children.size());
  if (index < 0 || index > childCount) {
    return failWith(
        MountError::IndexOutOfRange,
        QStringLiteral("Index %1 is outside 0..%2").arg(index).arg(childCount));
  }

  // An overlay's placeholder takes its slot; the overlay itself goes on top of
  // the root so no ancestor clips it and it stacks above every other view.
  QQuickItem* slotItem = child->item;
  if (auto placeholder = overlayPlaceholders_.constFind(childTag);
      placeholder != overlayPlaceholders_.constEnd()) {
    slotItem = placeholder.value();
    child->item->setParentItem(&rootItem_);
    child->item->setZ(1000000);
    child->item->setPosition(QPointF(0, 0));
  }
  slotItem->setParentItem(parentItem);

  // Append above the QML decorations, then order only against Fabric siblings.
  if (index < childCount) {
    slotItem->stackBefore(children.at(index));
  }

#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  // Fabric applies props before it inserts, so a subtree that moves under (or
  // out from under) an ancestor hiding its descendants is updated here.
  refreshAccessibilityExposure(*child->item);
#endif
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::markOverlay(Tag tag) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd() || !mounted->owned) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }
  if (overlayPlaceholders_.contains(tag)) {
    return MountError::None;
  }
  auto* placeholder = new QQuickItem();
  placeholder->setObjectName(QStringLiteral("rnqnxOverlayPlaceholder"));
  placeholder->setVisible(false);
  overlayPlaceholders_.insert(tag, placeholder);
  mountedPointers_.insert(placeholder);
  overlayItems_.insert(mounted->item);
  lastError_.clear();
  return MountError::None;
}

bool QtQuickMountingLayer::isOverlay(Tag tag) const {
  return overlayPlaceholders_.contains(tag);
}

QSizeF QtQuickMountingLayer::rootSize() const {
  return rootItem_.size();
}

MountError QtQuickMountingLayer::remove(
    Tag parentTag,
    Tag childTag,
    int index) {
  const auto parent = items_.constFind(parentTag);
  if (parent == items_.constEnd()) {
    return failWith(
        MountError::UnknownParent,
        QStringLiteral("Parent tag %1 is not mounted").arg(parentTag));
  }

  const auto child = items_.constFind(childTag);
  if (child == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag,
        QStringLiteral("Child tag %1 is not mounted").arg(childTag));
  }

  QQuickItem* parentItem = parent->item;
  if (auto* content = parentItem->property("contentItem").value<QQuickItem*>()) {
    parentItem = content;
  }

  QQuickItem* slotItem = overlayPlaceholders_.value(childTag, child->item);
  if (slotItem->parentItem() != parentItem) {
    return failWith(
        MountError::NotAChildOfParent,
        QStringLiteral("Tag %1 is not a child of tag %2")
            .arg(childTag)
            .arg(parentTag));
  }

  // React Native's Remove carries the index the child occupies. Disagreement
  // means our tree has diverged from the shadow tree, which is a defect worth
  // surfacing rather than papering over.
  const int actualIndex =
      static_cast<int>(mountedChildren(parentItem).indexOf(slotItem));
  if (actualIndex != index) {
    return failWith(
        MountError::IndexOutOfRange,
        QStringLiteral("Tag %1 is at index %2, not %3")
            .arg(childTag)
            .arg(actualIndex)
            .arg(index));
  }

  if (slotItem != child->item) {
    slotItem->setParentItem(nullptr);
  }
  child->item->setParentItem(nullptr);
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::destroy(Tag tag) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  if (!mounted->owned) {
    return failWith(
        MountError::UnknownTag,
        QStringLiteral("Tag %1 is the borrowed root and cannot be deleted")
            .arg(tag));
  }

  QQuickItem* item = mounted->item;
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  if (auto* bridge = item->findChild<QtTextInputBridge*>(QString(), Qt::FindDirectChildrenOnly)) bridge->invalidate();
#endif
  items_.erase(mounted);
  mountedPointers_.remove(item);
  overlayItems_.remove(item);
  if (QQuickItem* placeholder = overlayPlaceholders_.take(tag)) {
    mountedPointers_.remove(placeholder);
    delete placeholder;
  }

  // Defensive: a well-formed transaction removes before it deletes.
  if (item->parentItem() != nullptr) {
    item->setParentItem(nullptr);
  }
  delete item;

  lastError_.clear();
  return MountError::None;
}

namespace {

views::BorderEdges toBorderEdges(const ViewStyle& style) {
  const auto side = [](const ViewBorderSide& edge) {
    return views::BorderSide{static_cast<qreal>(edge.width), QColor::fromRgba(edge.color)};
  };
  return views::BorderEdges{
      .sides = {side(style.borderSides.top), side(style.borderSides.right),
                side(style.borderSides.bottom), side(style.borderSides.left)},
      .radii = {static_cast<qreal>(style.borderRadiusIsUniform ? style.borderRadius : style.topLeftRadius),
                static_cast<qreal>(style.borderRadiusIsUniform ? style.borderRadius : style.topRightRadius),
                static_cast<qreal>(style.borderRadiusIsUniform ? style.borderRadius : style.bottomRightRadius),
                static_cast<qreal>(style.borderRadiusIsUniform ? style.borderRadius : style.bottomLeftRadius)},
  };
}

}  // namespace

void QtQuickMountingLayer::applyBorderEdges(MountedItem& mounted, const ViewStyle& style, bool perEdge) {
  if (!perEdge) {
    delete mounted.borderEdges;
    mounted.borderEdges = nullptr;
    return;
  }
  if (mounted.borderEdges == nullptr) {
    mounted.borderEdges = new views::QtBorderEdgesItem(*mounted.item);
    // Over the QML background, under every mounted child. Children inserted
    // later are appended above it (insert()). An item with no React children
    // (a TextInput) gets it above its own QML content; Yoga insets that
    // content by the border widths, so the edges do not cover it.
    const QList<QQuickItem*> children = mountedChildren(mounted.item);
    if (!children.isEmpty()) {
      mounted.borderEdges->stackBefore(children.first());
    }
  }
  mounted.borderEdges->setBorder(toBorderEdges(style));
}

MountError QtQuickMountingLayer::updateStyle(Tag tag, const ViewStyle& style) {
  const auto mounted = items_.find(tag);
  if (mounted == items_.end()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  QQuickItem* item = mounted->item;
  item->setOpacity(static_cast<qreal>(style.opacity));

  // React Native's default is overflow: 'visible', so a View clips its
  // children only for hidden or scroll. Other items (ScrollView, TextInput,
  // Modal) set their own clip in QML and are left alone.
  if (mounted->genericView && style.overflow.has_value()) {
    item->setClip(*style.overflow != ViewOverflow::Visible);
  }

  // The QML View is now an Item with either a uniform Rectangle or a per-corner
  // Shape child. Set all properties on the root; the relevant child reads them.
  if (style.hasBackgroundColor) {
    item->setProperty("backgroundColor", QColor::fromRgba(style.backgroundColor));
  }
  // An item whose QML draws a uniform border (View, TextInput) draws differing
  // edges with its own item instead and keeps the Rectangle's border at zero.
  // A partial update (the native-driver animation path) carries no per-edge
  // border, so it leaves that alone.
  const bool partialUpdate = !style.carriesAccessibility;
  const bool keepPerEdgeBorder = partialUpdate && mounted->borderEdges != nullptr;
  const bool perEdgeBorder = keepPerEdgeBorder ||
      (mounted->drawsBorder && (!style.borderWidthIsUniform || !style.borderColorIsUniform));
  if (!keepPerEdgeBorder) {
    applyBorderEdges(*mounted, style, perEdgeBorder);
  }
  item->setProperty("borderWidth", perEdgeBorder ? qreal{0} : static_cast<qreal>(style.borderWidth));
  item->setProperty("borderColor", QColor::fromRgba(style.borderColor));
  item->setProperty("radius", static_cast<qreal>(style.borderRadius));
  item->setProperty("topLeftRadius", static_cast<qreal>(style.topLeftRadius));
  item->setProperty("topRightRadius", static_cast<qreal>(style.topRightRadius));
  item->setProperty("bottomRightRadius", static_cast<qreal>(style.bottomRightRadius));
  item->setProperty("bottomLeftRadius", static_cast<qreal>(style.bottomLeftRadius));
  item->setProperty("usePerCornerRadius", !style.borderRadiusIsUniform);

  if (style.borderWidth > 0.0F || style.hasBorderColor) {
    // `border` is a grouped property holding a QQuickPen. This is used when the
    // QML View is a plain Rectangle; it is ignored when the per-corner Shape is
    // active.
    if (auto* border = item->property("border").value<QObject*>()) {
      border->setProperty("width", static_cast<qreal>(style.borderWidth));
      if (style.hasBorderColor) {
        border->setProperty("color", QColor::fromRgba(style.borderColor));
      }
    }
  }

  // Apply the simple 2D transform operations. The base position is stored by
  // updateLayout so that translate can be applied on top of the layout frame.
  const auto baseX =
      item->property("layoutX").value<qreal>();
  const auto baseY =
      item->property("layoutY").value<qreal>();
  if (!roots_.contains(item)) {
    item->setX(baseX + static_cast<qreal>(style.translateX));
    item->setY(baseY + static_cast<qreal>(style.translateY));
  }
  item->setScale(static_cast<qreal>(style.scale));
  item->setRotation(static_cast<qreal>(style.rotation));

  // Forward accessibility information as dynamic QML properties. These do not
  // enable a screen reader by themselves, but they make the values observable
  // from C++ and QML for future accessibility integration or testing. A
  // partial update (native-driver animation) carries none and changes none.
  if (!style.carriesAccessibility) {
    lastError_.clear();
    return MountError::None;
  }
  item->setProperty("accessible", style.accessible);
  if (style.accessible) {
    item->setProperty(
        "accessibilityLabel",
        style.accessibilityLabel.isEmpty() ? QVariant() : QVariant(style.accessibilityLabel));
    item->setProperty(
        "accessibilityRole",
        style.accessibilityRole.isEmpty() ? QVariant() : QVariant(style.accessibilityRole));
    item->setProperty(
        "accessibilityHint",
        style.accessibilityHint.isEmpty() ? QVariant() : QVariant(style.accessibilityHint));
    item->setProperty(
        "accessibilityValue",
        style.accessibilityValue.isEmpty() ? QVariant() : QVariant(style.accessibilityValue));
    item->setProperty("accessibilityStateDisabled", style.accessibilityStateDisabled);
    item->setProperty("accessibilityStateSelected", style.accessibilityStateSelected);
    item->setProperty("accessibilityStateChecked", style.accessibilityStateChecked);
  }

#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  if (mounted->accessibilityHost) {
    if (!style.accessible) {
      for (const auto* name : {"accessibilityLabel", "accessibilityRole", "accessibilityHint", "accessibilityValue"}) {
        item->setProperty(name, QVariant());
      }
      for (const auto* name : {"accessibilityStateDisabled", "accessibilityStateSelected", "accessibilityStateChecked"}) {
        item->setProperty(name, false);
      }
    }
    QString error;
    if (!applyAccessibility(*item, *mounted->accessibilityHost, style, error)) {
      return failWith(MountError::UnsupportedAccessibility, error);
    }
  }
#endif
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateTextInput(
    Tag tag,
    const TextInputStyle& style) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  QPointer<QQuickItem> item = mounted->item;
#else
  QQuickItem* item = mounted->item;
#endif

#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  QPointer<QtTextInputBridge> bridge = textInputBridge(tag);
  if (bridge == nullptr) return failWith(MountError::UnsupportedTextInput, QStringLiteral("TextInput editor unavailable"));
  bridge->beginJSUpdate();
  struct EndUpdate {
    QPointer<QtTextInputBridge> bridge;
    bool active{true};
    ~EndUpdate() { if (active && bridge) bridge->cancelJSUpdate(); }
    void finish() {
      active = false; // Observers may throw. Cleanup must not finish twice.
      if (bridge) bridge->endJSUpdate();
    }
  } endUpdate{bridge};
  const auto applyProperties = [&]() -> MountError {
  if (!bridge->configure(style.secure, style.multiline)) {
    return failWith(MountError::UnsupportedTextInput, QStringLiteral("Secure multiline TextInput is unsupported"));
  }
  if (!item || !bridge) return failWith(MountError::UnknownTag, QStringLiteral("TextInput target removed during update"));
  try {
    bridge->applyJS(style.mostRecentEventCount, style.text, style.selectionStart, style.selectionEnd);
  } catch (const std::exception&) {
    return failWith(MountError::IndexOutOfRange, QStringLiteral("Invalid TextInput update"));
  }
  if (!item || !bridge) return failWith(MountError::UnknownTag, QStringLiteral("TextInput target removed during update"));
#else
  // The editable control is inside a wrapper; set text on the actual
  // TextInput/TextEdit so the cursor and user input are not reset.
  QQuickItem* textField = item->findChild<QQuickItem*>(
      style.multiline ? "qnx-text-edit" : "qnx-text-input");
  if (textField && textField->property("text").toString() != style.text) {
    textField->setProperty("text", style.text);
  }
#endif

  if (style.fontSize > 0.0F || !style.fontFamily.isEmpty()) {
    QFont font = item->property("font").value<QFont>();
    if (style.fontSize > 0.0F) {
      font.setPixelSize(static_cast<int>(style.fontSize));
    }
    if (!style.fontFamily.isEmpty()) {
      font.setFamily(resolveFontFamily(style.fontFamily));
    }
    item->setProperty("font", font);
  }
  if (style.hasColor) {
    item->setProperty("color", QColor::fromRgba(style.color));
  }

  item->setProperty("readOnly", style.readOnly);
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  if (!item || !bridge) return failWith(MountError::UnknownTag, QStringLiteral("TextInput target removed during update"));
#endif
  // TextInput.Normal is 0 and TextInput.Password is 2
  // (lib/QtQuick.framework/Headers/qquicktextinput_p.h, EchoMode).
  item->setProperty("echoMode", style.secure ? 2 : 0);
  if (style.maxLength > 0) {
    item->setProperty("maximumLength", style.maxLength);
  }
  item->setProperty("multiline", style.multiline);
  item->setProperty("inputMethodHints", style.inputMethodHints);
  item->setProperty("enterKeyType", style.enterKeyType);
  item->setProperty("paddingLeft", static_cast<qreal>(style.insetLeft));
  item->setProperty("paddingTop", static_cast<qreal>(style.insetTop));
  item->setProperty("paddingRight", static_cast<qreal>(style.insetRight));
  item->setProperty("paddingBottom", static_cast<qreal>(style.insetBottom));
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  if (!item || !bridge) return failWith(MountError::UnknownTag, QStringLiteral("TextInput target removed during update"));
#endif
  if (!style.placeholder.isEmpty()) {
    item->setProperty("placeholderText", style.placeholder);
  }
  if (style.hasPlaceholderTextColor) {
    item->setProperty(
        "placeholderTextColor", QColor::fromRgba(style.placeholderTextColor));
  }

  lastError_.clear();
  return MountError::None;
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
  };
  const auto result = applyProperties();
  const auto detail = lastError_;
  endUpdate.finish(); // All Qt property/focus setter frames have returned.
  if (result != MountError::None) {
    lastError_ = detail;
    return result;
  }
  if (!item || !bridge || itemForTag(tag) != item.data()) {
    return failWith(MountError::UnknownTag, QStringLiteral("TextInput target removed during update"));
  }
  lastError_.clear();
  return MountError::None;
#endif
}

#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
QtTextInputBridge* QtQuickMountingLayer::textInputBridge(Tag tag) {
  auto* item = itemForTag(tag);
  if (item == nullptr || !item->property("text").isValid()) return nullptr;
  if (auto* bridge = item->findChild<QtTextInputBridge*>(QString(), Qt::FindDirectChildrenOnly)) return bridge;
  return new QtTextInputBridge(*item);
}
MountError QtQuickMountingLayer::setTextAndSelection(Tag tag, int count,
    const std::optional<QString>& text, int start, int end) {
  auto* bridge = textInputBridge(tag);
  if (bridge == nullptr) return failWith(MountError::UnknownTag, QStringLiteral("TextInput target unavailable"));
  try { bridge->applyJS(count, text, start, end); }
  catch (const std::exception&) {
    return failWith(MountError::IndexOutOfRange, QStringLiteral("Invalid TextInput update"));
  }
  lastError_.clear();
  return MountError::None;
}
#endif

MountError QtQuickMountingLayer::focusTextInput(Tag tag) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }
  mounted->item->forceActiveFocus();
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::blurTextInput(Tag tag) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }
  mounted->item->setFocus(false);
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateActivityIndicator(
    Tag tag,
    const ActivityIndicatorStyle& style) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  QQuickItem* item = mounted->item;
  item->setProperty("animating", style.animating);
  item->setProperty("hidesWhenStopped", style.hidesWhenStopped);
  item->setProperty("size", style.size);
  if (style.hasColor) {
    item->setProperty("color", QColor::fromRgba(style.color));
  }

  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateSwitch(
    Tag tag,
    const SwitchStyle& style) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  QQuickItem* item = mounted->item;
  item->setProperty("value", style.value);
  item->setProperty("disabled", style.disabled);
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  // A disabled Switch is a disabled control (its MouseArea already ignores
  // input), so Qt's accessibility state reads `disabled` from enablement.
  item->setEnabled(!style.disabled);
#endif
  if (style.hasTrackOnColor) {
    item->setProperty("trackOnColor", QColor::fromRgba(style.trackOnColor));
  }
  if (style.hasTrackOffColor) {
    item->setProperty("trackOffColor", QColor::fromRgba(style.trackOffColor));
  }
  if (style.hasThumbColor) {
    item->setProperty("thumbColor", QColor::fromRgba(style.thumbColor));
  }

  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateText(
    Tag tag,
    const TextStyle& style) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  QQuickItem* item = mounted->item;

  // The text layout manager measures with wrapping, so the item has to wrap
  // too. Without this the measured height says two lines while the paint says
  // one, and the text runs outside its own frame.
  if (style.maximumNumberOfLines == 1) {
    item->setProperty("wrapMode", 0);  // Text.NoWrap
    item->setProperty("elide", style.elideMode);
  } else if (style.maximumNumberOfLines > 1) {
    item->setProperty("wrapMode", 4);  // Text.Wrap
    item->setProperty("maximumLineCount", style.maximumNumberOfLines);
    item->setProperty("elide", style.elideMode);
  } else {
    item->setProperty("wrapMode", 4);  // Text.Wrap
  }

  // Rich text preserves per-fragment styling; plain text is used otherwise so
  // that markup characters in ordinary strings are never interpreted.
  if (style.mixedStyles) {
    item->setProperty("textFormat", 1);  // Text.RichText
    item->setProperty("text", style.richText);
  } else {
    item->setProperty("textFormat", 0);  // Text.PlainText
    item->setProperty("text", style.text);
  }
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  // The plain content is the accessible name when no label is given; the
  // displayed `text` can be rich-text markup. updateStyle applies it.
  item->setProperty("accessibilityText", style.text);
#endif

  // `font` is a grouped property holding a QFont value. It is built by
  // makeQFont, the function the text layout manager measures with, so the
  // item paints the font that was measured, weight, slant, spacing and
  // decoration included. Rich text starts from Qt's default font, as each
  // fragment is measured from it, and every span carries its own font CSS.
  item->setProperty(
      "font", makeQFont(style.mixedStyles ? TextFont{} : style.font));

  // Alignment and line height are paragraph properties of Qt Quick's Text and
  // apply to plain and rich text alike.
  if (style.horizontalAlignment != 0) {
    item->setProperty("horizontalAlignment", style.horizontalAlignment);
  } else {
    // Back to the implicit alignment, which follows the text direction, rather
    // than pinning it to the left.
    const QMetaObject* meta = item->metaObject();
    const int index = meta->indexOfProperty("horizontalAlignment");
    if (index >= 0 && meta->property(index).isResettable()) {
      meta->property(index).reset(item);
    }
  }
  if (style.lineHeight > 0.0F) {
    item->setProperty("lineHeightMode", 1);  // Text.FixedHeight
    item->setProperty("lineHeight", static_cast<qreal>(style.lineHeight));
  } else {
    item->setProperty("lineHeightMode", 0);  // Text.ProportionalHeight
    item->setProperty("lineHeight", 1.0);
  }
  if (style.hasColor) {
    item->setProperty("color", QColor::fromRgba(style.color));
  }
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateImageSource(
    Tag tag,
    const QString& uri) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  mounted->item->setProperty(
      "source", QUrl(factory_.resolveImageSource(uri)));
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateImageFillMode(Tag tag, int fillMode) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  mounted->item->setProperty("fillMode", fillMode);
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateImageLoadingSource(
    Tag tag,
    const QString& uri) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  mounted->item->setProperty(
      "loadingSource", QUrl(factory_.resolveImageSource(uri)));
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateScrollContentSize(Tag tag) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  auto* content = mounted->item->property("contentItem").value<QQuickItem*>();
  if (content == nullptr) {
    // Not a scrollable item; nothing to compute.
    return MountError::None;
  }

  qreal width = 0;
  qreal height = 0;
  for (const QQuickItem* child : content->childItems()) {
    width = std::max(width, child->x() + child->width());
    height = std::max(height, child->y() + child->height());
  }

  mounted->item->setProperty("contentWidth", width);
  mounted->item->setProperty("contentHeight", height);
  lastError_.clear();
  return MountError::None;
}

QList<QQuickItem*> QtQuickMountingLayer::scrollContentChildren(Tag tag) const {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) return {};
  auto* content = mounted->item->property("contentItem").value<QQuickItem*>();
  if (content == nullptr) return {};
  const QList<QQuickItem*> containers = mountedChildren(content);
  if (containers.isEmpty()) return {};
  return mountedChildren(containers.front());
}

MountError QtQuickMountingLayer::scrollTo(Tag tag, double x, double y, bool) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  mounted->item->setProperty("contentX", static_cast<qreal>(x));
  mounted->item->setProperty("contentY", static_cast<qreal>(y));
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::scrollToEnd(
    Tag tag,
    bool /*animated*/,
    bool horizontal) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  const auto contentWidth =
      mounted->item->property("contentWidth").toDouble();
  const auto contentHeight =
      mounted->item->property("contentHeight").toDouble();
  const auto itemWidth = mounted->item->width();
  const auto itemHeight = mounted->item->height();

  if (horizontal) {
    mounted->item->setProperty(
        "contentX", std::max(0.0, contentWidth - itemWidth));
  } else {
    mounted->item->setProperty(
        "contentY", std::max(0.0, contentHeight - itemHeight));
  }
  lastError_.clear();
  return MountError::None;
}

MountError QtQuickMountingLayer::updateLayout(
    Tag tag,
    const LayoutFrame& frame) {
  const auto mounted = items_.constFind(tag);
  if (mounted == items_.constEnd()) {
    return failWith(
        MountError::UnknownTag, QStringLiteral("Tag %1 is not mounted").arg(tag));
  }

  QQuickItem* item = mounted->item;
  if (roots_.contains(item)) {
    // The host owns where the surface root sits in the window (below the
    // window chrome's title bar, for example). Yoga reports the root at 0,0,
    // so moving it here would slide the app up under the bar.
    item->setWidth(static_cast<qreal>(frame.width));
    item->setHeight(static_cast<qreal>(frame.height));
    lastError_.clear();
    return MountError::None;
  }
  if (overlayItems_.contains(item)) {
    // Yoga places a Modal where it sits in the tree; on screen it covers the
    // surface root from its top-left corner.
    item->setProperty("layoutX", 0.0);
    item->setProperty("layoutY", 0.0);
    item->setPosition(QPointF(0, 0));
    item->setWidth(frame.width > 0 ? static_cast<qreal>(frame.width) : rootItem_.width());
    item->setHeight(frame.height > 0 ? static_cast<qreal>(frame.height) : rootItem_.height());
    lastError_.clear();
    return MountError::None;
  }
  item->setProperty("layoutX", static_cast<qreal>(frame.x));
  item->setProperty("layoutY", static_cast<qreal>(frame.y));
  item->setX(static_cast<qreal>(frame.x));
  item->setY(static_cast<qreal>(frame.y));
  item->setWidth(static_cast<qreal>(frame.width));
  item->setHeight(static_cast<qreal>(frame.height));

  lastError_.clear();
  return MountError::None;
}

}  // namespace rnqnx::fabric
