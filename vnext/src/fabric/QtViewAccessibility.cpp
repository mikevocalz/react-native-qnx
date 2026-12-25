#include "react-native-qnx/fabric/QtViewAccessibility.h"
#include "react-native-qnx/fabric/QtAccessibilityEvents.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include <QAccessible>
#include <QList>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QThread>
#include <optional>
#include <utility>
#include <vector>

namespace rnqnx::fabric {
namespace {
// What one Qt node reports. Built from RN props first, then written in one
// pass, so a node never shows a mix of old and new metadata.
struct NodeSemantics {
  bool expose{false};
  QAccessible::Role role{QAccessible::Client};
  QString name;
  QString description;
  bool selected{false};
  bool checkable{false};
  bool checked{false};
  bool mixed{false};
  std::optional<bool> expanded;
  bool multiLine{false};
  bool searchEdit{false};
  bool editor{false};
};

// Writes through the item's own QML context: the attached object is created on
// first write and is owned by the item.
class AttachedWriter {
 public:
  explicit AttachedWriter(QQuickItem& item) : target_(&item), context_(qmlContext(&item)) {}
  bool valid() const { return target_ && context_; }
  bool write(const char* path, const QVariant& value) {
    return target_ && context_ && QQmlProperty::write(target_, QString::fromLatin1(path), value, context_);
  }

 private:
  QPointer<QQuickItem> target_;
  QPointer<QQmlContext> context_;
};

// Dynamic properties the bridge keeps on items. kExposed sits on the node whose
// Accessible.ignored the bridge owns (the item, or a TextInput's visible
// editor) and records what that node's own props ask for. kUnderHidden records
// the ancestor hiding last applied to an item, so an insert walks a subtree
// only when that changes. kHidesDescendants sits on a host item whose props
// hide every descendant.
constexpr const char* kExposed = "rnqnxAccessibleExposed";
constexpr const char* kUnderHidden = "rnqnxAccessibleUnderHiddenAncestor";
constexpr const char* kHidesDescendants = "rnqnxAccessibleHidesDescendants";

bool hidesDescendants(const QQuickItem& item) {
  return item.property(kHidesDescendants).toBool();
}

bool hiddenByAncestor(const QQuickItem& item) {
  for (const QQuickItem* parent = item.parentItem(); parent != nullptr; parent = parent->parentItem()) {
    if (hidesDescendants(*parent)) return true;
  }
  return false;
}

// Qt's Accessible.ignored leaves an item's children in the tree (they are
// promoted to its parent, QAccessibleQuickItem::childItems), so hiding a
// subtree writes every node the bridge owns below it.
void applyAncestorHiding(QQuickItem& node, bool underHidden) {
  const QVariant previous = node.property(kUnderHidden);
  const QVariant exposed = node.property(kExposed);
  if (!previous.isValid() && !exposed.isValid()) return;
  if (previous.isValid() && previous.toBool() == underHidden) return;
  node.setProperty(kUnderHidden, underHidden);
  if (exposed.isValid()) {
    AttachedWriter writer(node);
    if (writer.valid()) writer.write("Accessible.ignored", !exposed.toBool() || underHidden);
  }
}

// Iterative, so a deep tree cannot exhaust the stack.
void refreshDescendants(QQuickItem& root, bool hidden) {
  std::vector<std::pair<QQuickItem*, bool>> pending{{&root, hidden}};
  while (!pending.empty()) {
    const auto [parent, parentHidden] = pending.back();
    pending.pop_back();
    const auto children = parent->childItems();
    for (QQuickItem* child : children) {
      applyAncestorHiding(*child, parentHidden);
      pending.emplace_back(child, parentHidden || hidesDescendants(*child));
    }
  }
}

bool hideNode(QQuickItem& node) {
  node.setProperty(kExposed, false);
  AttachedWriter writer(node);
  return writer.valid() && writer.write("Accessible.ignored", true);
}

// Hides first, including on rejection: a previous name must never stay visible
// after an unsupported role or a partially failed update.
bool writeNode(QQuickItem& node, const NodeSemantics& semantics, bool supported, QString& error) {
  AttachedWriter writer(node);
  if (!writer.valid()) {
    error = QStringLiteral("Accessibility requires a QML context");
    return false;
  }
  node.setProperty(kExposed, false);
  if (!writer.write("Accessible.ignored", true)) {
    error = QStringLiteral("Qt Accessible attached properties unavailable");
    return false;
  }
  const bool on = semantics.expose;
  const bool checkable = on && semantics.checkable;
  bool ok = true;
  ok &= writer.write("Accessible.name", on ? semantics.name : QString());
  ok &= writer.write("Accessible.description", on ? semantics.description : QString());
  ok &= writer.write("Accessible.role", on ? semantics.role : QAccessible::Client);
  ok &= writer.write("Accessible.selected", on && semantics.selected);
  ok &= writer.write("Accessible.checkable", checkable);
  ok &= writer.write("Accessible.checked", checkable && semantics.checked);
  ok &= writer.write("Accessible.checkStateMixed", checkable && semantics.mixed);
  if (semantics.editor) {
    ok &= writer.write("Accessible.multiLine", on && semantics.multiLine);
    ok &= writer.write("Accessible.searchEdit", on && semantics.searchEdit);
  } else {
    // Qt 6.12's attached expandable/expanded (qquickaccessibleattached_p.h
    // STATE_PROPERTY) report the state for every role. The older Button-only
    // `expandable`/`expanded` item properties are not used: Qt's toggle action
    // would flip them without telling React.
    const bool expandable = on && semantics.expanded.has_value();
    ok &= writer.write("Accessible.expandable", expandable);
    ok &= writer.write("Accessible.expanded", expandable && *semantics.expanded);
  }
  if (!ok) {
    error = QStringLiteral("Qt Accessible metadata update failed");
    return false;
  }
  if (!supported) {
    error = QStringLiteral("Unsupported accessibility View role");
    return false;
  }
  const bool underHidden = hiddenByAncestor(node);
  node.setProperty(kUnderHidden, underHidden);
  if (!writer.write("Accessible.ignored", !on || underHidden)) {
    error = QStringLiteral("Qt Accessible exposure update failed");
    return false;
  }
  node.setProperty(kExposed, on);
  return true;
}

bool followsAccessible(AccessibilityHost host) {
  return host == AccessibilityHost::View || host == AccessibilityHost::Image || host == AccessibilityHost::ScrollView;
}

bool carriesRangeValue(AccessibilityHost host) {
  return host == AccessibilityHost::View || host == AccessibilityHost::ScrollView ||
         host == AccessibilityHost::ActivityIndicator;
}

// QAccessibleQuickItem's value interface reads these item properties for range
// roles. Dynamic properties are removed again with an invalid QVariant.
void writeRangeValue(QQuickItem& item, bool range, const ViewStyle& style) {
  const auto toVariant = [](const std::optional<int>& value) { return value ? QVariant(*value) : QVariant(); };
  item.setProperty("value", range ? toVariant(style.accessibilityValueNow) : QVariant());
  item.setProperty("minimumValue", range ? toVariant(style.accessibilityValueMin) : QVariant());
  item.setProperty("maximumValue", range ? toVariant(style.accessibilityValueMax) : QVariant());
}

// Live regions announce a changed name, as Android does for
// accessibilityLiveRegion. The first application only records the name.
void announceLiveChange(QQuickItem& item, const NodeSemantics& semantics, const ViewStyle& style) {
  static constexpr const char* kLastName = "rnqnxLiveRegionName";
  if (!semantics.expose || item.property(kUnderHidden).toBool() ||
      style.accessibilityLiveRegion == LiveRegion::None) {
    item.setProperty(kLastName, QVariant());
    return;
  }
  const auto previous = item.property(kLastName);
  item.setProperty(kLastName, semantics.name);
  if (previous.isValid() && previous.toString() != semantics.name && !semantics.name.isEmpty()) {
    announceForAccessibility(item, semantics.name, style.accessibilityLiveRegion == LiveRegion::Assertive);
  }
}

QList<QQuickItem*> placeholderTexts(QQuickItem& field) {
  QList<QQuickItem*> found;
  for (auto* child : field.childItems()) {
    if (child->inherits("QQuickText")) found.append(child);
  }
  return found;
}

// A TextInput is a FocusScope wrapping a Qt TextInput (single line) or TextEdit
// (multiline) and a placeholder Text. Qt already reports the editors as
// EditableText with their focus, read-only and password state, and a masked
// value for secure entry. RN metadata goes on the visible editor; the wrapper
// is left out of the tree and the placeholder folds into the editor's name.
bool applyTextInput(QQuickItem& field, const ViewStyle& style, const NodeSemantics& base, bool supported,
                    QString& error) {
  auto* single = field.findChild<QQuickItem*>(QStringLiteral("qnx-text-input"));
  auto* multi = field.findChild<QQuickItem*>(QStringLiteral("qnx-text-edit"));
  if (!single || !multi) {
    // A custom TextInput component: describe the item itself, unless it may
    // hold a secret, because Qt reads its `text` property as the value.
    NodeSemantics node = base;
    node.editor = true;
    node.expose = base.expose && field.property("echoMode").toInt() == 0;
    return writeNode(field, node, supported, error);
  }
  const bool multiline = field.property("multiline").toBool();
  auto* active = multiline ? multi : single;
  auto* inactive = multiline ? single : multi;
  bool ok = hideNode(*inactive);
  for (auto* placeholder : placeholderTexts(field)) ok &= hideNode(*placeholder);
  if (!ok) {
    error = QStringLiteral("Qt Accessible attached properties unavailable");
    return false;
  }
  NodeSemantics editor = base;
  editor.editor = true;
  editor.multiLine = multiline;
  editor.searchEdit = accessibilityRoleIsSearch(style.role, style.accessibilityRole);
  if (editor.name.isEmpty()) editor.name = field.property("placeholderText").toString();
  if (!writeNode(*active, editor, supported, error)) return false;
  announceLiveChange(*active, editor, style);
  return true;
}

// The node's own semantics; the caller handles descendant hiding.
bool applyNode(QQuickItem& item, AccessibilityHost host, const ViewStyle& style, QString& error) {
  const auto role = accessibilityRoleFor(style.role, style.accessibilityRole, host);
  // Hiding the descendants always hides the node itself too.
  const bool hidden = style.accessibilityHidden || style.accessibilityHidesDescendants;
  const bool requested = !hidden && (style.accessible || !followsAccessible(host));
  const bool supported = !requested || role.has_value();

  NodeSemantics semantics;
  semantics.expose = requested && supported;
  semantics.role = role.value_or(QAccessible::Client);
  semantics.name = style.accessibilityLabel;
  semantics.description = style.accessibilityHint;
  semantics.selected = style.accessibilityStateSelected;
  semantics.checkable = style.accessibilityStateCheckable;
  semantics.checked = style.accessibilityStateChecked;
  semantics.mixed = style.accessibilityStateMixed;
  semantics.expanded = style.accessibilityStateExpanded;
  switch (host) {
    case AccessibilityHost::Text:
      if (semantics.name.isEmpty()) semantics.name = item.property("accessibilityText").toString();
      break;
    case AccessibilityHost::Switch:
      // RN's Switch reports its state through `value`, not accessibilityState.
      semantics.checkable = true;
      semantics.checked = item.property("value").toBool();
      semantics.mixed = false;
      break;
    case AccessibilityHost::TextInput:
      return applyTextInput(item, style, semantics, supported, error);
    default:
      break;
  }
  if (carriesRangeValue(host)) {
    writeRangeValue(item, semantics.expose && accessibilityRoleHasRangeValue(semantics.role), style);
  }
  if (!writeNode(item, semantics, supported, error)) return false;
  announceLiveChange(item, semantics, style);
  return true;
}

}  // namespace

bool applyAccessibility(QQuickItem& item, AccessibilityHost host, const ViewStyle& style, QString& error) {
  error.clear();
  if (QThread::currentThread() != item.thread()) {
    error = QStringLiteral("Accessibility requires the item's Qt owner");
    return false;
  }
  if (!qmlContext(&item)) {
    error = QStringLiteral("Accessibility requires a QML context");
    return false;
  }
  const bool hidDescendants = hidesDescendants(item);
  item.setProperty(kHidesDescendants, style.accessibilityHidesDescendants ? QVariant(true) : QVariant());
  const bool ok = applyNode(item, host, style, error);
  if (hidDescendants != style.accessibilityHidesDescendants) {
    refreshDescendants(item, style.accessibilityHidesDescendants || hiddenByAncestor(item));
  }
  return ok;
}

bool applyViewAccessibility(QQuickItem& item, const ViewStyle& style, QString& error) {
  return applyAccessibility(item, AccessibilityHost::View, style, error);
}

void refreshAccessibilityExposure(QQuickItem& item) {
  if (QThread::currentThread() != item.thread()) return;
  const bool underHidden = hiddenByAncestor(item);
  if (item.property(kUnderHidden).toBool() == underHidden) return;
  item.setProperty(kUnderHidden, underHidden);
  if (const QVariant exposed = item.property(kExposed); exposed.isValid()) {
    AttachedWriter writer(item);
    if (writer.valid()) writer.write("Accessible.ignored", !exposed.toBool() || underHidden);
  }
  refreshDescendants(item, underHidden || hidesDescendants(item));
}

QQuickItem* exposedAccessibilityNode(QQuickItem& item) {
  const auto exposed = [](const QQuickItem& node) {
    return node.property(kExposed).toBool() && !node.property(kUnderHidden).toBool();
  };
  if (exposed(item)) return &item;
  // A TextInput's semantics live on its visible editor (applyTextInput).
  for (const auto& name : {QStringLiteral("qnx-text-input"), QStringLiteral("qnx-text-edit")}) {
    auto* editor = item.findChild<QQuickItem*>(name, Qt::FindDirectChildrenOnly);
    if (editor != nullptr && exposed(*editor)) return editor;
  }
  return nullptr;
}
}  // namespace rnqnx::fabric
