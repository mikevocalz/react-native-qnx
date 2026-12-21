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
#include <QtGlobal>
#include <optional>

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

bool hideNode(QQuickItem& node) {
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
    // QAccessibleQuickItem::state reads these for Button on every Qt release;
    // Qt 6.12 adds the attached form for every role.
    const bool expandable = on && semantics.expanded.has_value();
    node.setProperty("expandable", expandable ? QVariant(true) : QVariant());
    node.setProperty("expanded", expandable ? QVariant(*semantics.expanded) : QVariant());
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    ok &= writer.write("Accessible.expandable", expandable);
    ok &= writer.write("Accessible.expanded", expandable && *semantics.expanded);
#endif
  }
  if (!ok) {
    error = QStringLiteral("Qt Accessible metadata update failed");
    return false;
  }
  if (!supported) {
    error = QStringLiteral("Unsupported accessibility View role");
    return false;
  }
  if (!writer.write("Accessible.ignored", !on)) {
    error = QStringLiteral("Qt Accessible exposure update failed");
    return false;
  }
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
  if (!semantics.expose || style.accessibilityLiveRegion == LiveRegion::None) {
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
  const auto role = accessibilityRoleFor(style.role, style.accessibilityRole, host);
  const bool requested = !style.accessibilityHidden && (style.accessible || !followsAccessible(host));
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

bool applyViewAccessibility(QQuickItem& item, const ViewStyle& style, QString& error) {
  return applyAccessibility(item, AccessibilityHost::View, style, error);
}
}  // namespace rnqnx::fabric
