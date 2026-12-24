// SPDX-License-Identifier: MIT
// Native Qt semantic-tree checks for every mounted host kind, the full React
// Native role table and the accessibility events. Queries real QAccessible
// interfaces; no OS accessibility consumer (screen reader) is exercised.
#include "react-native-qnx/fabric/QtAccessibilityEvents.h"
#include "react-native-qnx/fabric/QtAccessibilityRoles.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/QtViewAccessibility.h"
#include "react-native-qnx/views/QtTextInputQml.h"
#include <QAccessible>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStringList>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace rnqnx::fabric;
namespace {
void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

struct Recorded {
  QAccessible::Event type;
  QObject* object;
  QString message;
  bool assertive;
};
std::vector<Recorded>& recorded() {
  static std::vector<Recorded> events;
  return events;
}
void recordEvent(QAccessibleEvent* event) {
  if (event->type() != QAccessible::Focus && event->type() != QAccessible::Announcement) return;
  Recorded entry{event->type(), event->object(), {}, false};
  if (event->type() == QAccessible::Announcement) {
    const auto* announcement = static_cast<QAccessibleAnnouncementEvent*>(event);
    entry.message = announcement->message();
    entry.assertive = announcement->politeness() == QAccessible::AnnouncementPoliteness::Assertive;
  }
  recorded().push_back(entry);
}

class Fixture {
 public:
  Fixture() {
    window_.resize(400, 400);
    parent_ = make("import QtQuick\nItem {}");
    parent_->setParentItem(window_.contentItem());
    parent_->setSize(QSizeF(400, 400));
    ViewStyle group;
    group.accessible = true;
    group.accessibilityLabel = QStringLiteral("Fixture group");
    QString error;
    require(applyViewAccessibility(*parent_, group, error), "group semantics failed");
    window_.show();
  }
  QQuickItem* make(const QByteArray& qml) {
    QQmlComponent component(&engine_);
    component.setData(qml, QUrl());
    require(component.isReady(), "fixture QML unavailable");
    auto* item = qobject_cast<QQuickItem*>(component.create());
    require(item, "fixture item unavailable");
    owned_.emplace_back(item);
    if (parent_) {
      item->setParentItem(parent_);
      item->setSize(QSizeF(200, 40));
    }
    return item;
  }
  QAccessibleInterface* tree() { return QAccessible::queryAccessibleInterface(parent_); }
  QQuickItem* root() { return parent_; }

 private:
  QQmlEngine engine_;
  QQuickWindow window_;
  QQuickItem* parent_{nullptr};
  std::vector<std::unique_ptr<QObject>> owned_;
};

QAccessibleInterface* only(Fixture& fixture) {
  auto* tree = fixture.tree();
  require(tree && tree->childCount() == 1, "expected exactly one exposed child");
  return tree->child(0);
}

void roleTable() {
  // Every accessibilityRole and role value React Native 0.88.1 defines
  // (AccessibilityPrimitives.h). A missing entry would hide the node.
  const QStringList accessibilityRoles{
      "button", "dropdownlist", "togglebutton", "link", "search", "image", "keyboardkey", "text", "adjustable",
      "imagebutton", "header", "summary", "alert", "checkbox", "combobox", "menu", "menubar", "menuitem",
      "progressbar", "radio", "radiogroup", "scrollbar", "spinbutton", "switch", "tab", "tabbar", "tablist", "timer",
      "list", "toolbar", "grid", "pager", "scrollview", "horizontalscrollview", "viewgroup", "webview",
      "drawerlayout", "slidingdrawer", "iconmenu"};
  const QStringList ariaRoles{
      "alert", "alertdialog", "application", "article", "banner", "button", "cell", "checkbox", "columnheader",
      "combobox", "complementary", "contentinfo", "definition", "dialog", "directory", "document", "feed", "figure",
      "form", "grid", "group", "heading", "img", "link", "list", "listitem", "log", "main", "marquee", "math", "menu",
      "menubar", "menuitem", "meter", "navigation", "note", "option", "progressbar", "radio", "radiogroup",
      "region", "row", "rowgroup", "rowheader", "scrollbar", "searchbox", "separator", "slider", "spinbutton",
      "status", "summary", "switch", "tab", "table", "tablist", "tabpanel", "term", "timer", "toolbar", "tooltip",
      "tree", "treegrid", "treeitem"};
  for (const auto& name : accessibilityRoles) {
    const auto role = accessibilityRoleFor({}, name, AccessibilityHost::View);
    require(role && *role != QAccessible::NoRole, "accessibilityRole without a Qt role");
  }
  for (const auto& name : ariaRoles) {
    const auto role = accessibilityRoleFor(name, {}, AccessibilityHost::View);
    require(role && *role != QAccessible::NoRole, "role without a Qt role");
  }
  const auto view = AccessibilityHost::View;
  require(accessibilityRoleFor({}, QStringLiteral("adjustable"), view) == QAccessible::Slider, "adjustable");
  require(accessibilityRoleFor({}, QStringLiteral("header"), view) == QAccessible::Heading, "header");
  require(accessibilityRoleFor(QStringLiteral("img"), {}, view) == QAccessible::Graphic, "img");
  require(accessibilityRoleFor(QStringLiteral("heading"), QStringLiteral("button"), view) == QAccessible::Heading,
          "role must win over accessibilityRole");
  require(accessibilityRoleFor(QStringLiteral("presentation"), QStringLiteral("link"), view) == QAccessible::Link,
          "presentation defers to accessibilityRole");
  require(!accessibilityRoleFor({}, QStringLiteral("unsupported-fixture-role"), view), "unknown accessibilityRole");
  require(!accessibilityRoleFor(QStringLiteral("unsupported-fixture-role"), {}, view), "unknown role");
  require(accessibilityRoleFor({}, {}, AccessibilityHost::Text) == QAccessible::StaticText &&
          accessibilityRoleFor({}, QStringLiteral("none"), AccessibilityHost::TextInput) == QAccessible::EditableText &&
          accessibilityRoleFor({}, {}, AccessibilityHost::Image) == QAccessible::Graphic &&
          accessibilityRoleFor({}, {}, AccessibilityHost::Switch) == QAccessible::Switch,
          "host default roles");
  require(accessibilityHostFor(QStringLiteral("Text")) == AccessibilityHost::Text &&
          !accessibilityHostFor(QStringLiteral("RNQnxModal")), "host lookup");
}

void text() {
  Fixture fixture;
  auto* item = fixture.make("import QtQuick\nText { text: '<b>Hello</b>'; textFormat: Text.RichText }");
  item->setProperty("accessibilityText", QStringLiteral("Hello"));
  ViewStyle style;  // Text is exposed although `accessible` defaults to false.
  QString error;
  require(applyAccessibility(*item, AccessibilityHost::Text, style, error), "text semantics failed");
  auto* iface = only(fixture);
  require(iface->object() == item && iface->role() == QAccessible::StaticText &&
          iface->text(QAccessible::Name) == QStringLiteral("Hello"), "text name must be the plain content");
  style.accessibilityLabel = QStringLiteral("Greeting");
  style.accessibilityRole = QStringLiteral("header");
  style.accessibilityStateSelected = true;
  require(applyAccessibility(*item, AccessibilityHost::Text, style, error), "text update failed");
  require(iface->role() == QAccessible::Heading && iface->text(QAccessible::Name) == style.accessibilityLabel &&
          iface->state().selected, "text label/role/state");
  style.accessibilityHidden = true;
  require(applyAccessibility(*item, AccessibilityHost::Text, style, error) && fixture.tree()->childCount() == 0,
          "hidden text stayed exposed");
}

void textInput() {
  Fixture fixture;
  auto* field = fixture.make(QByteArray(rnqnx::views::textInputQml()));
  auto* single = field->findChild<QQuickItem*>(QStringLiteral("qnx-text-input"));
  auto* multi = field->findChild<QQuickItem*>(QStringLiteral("qnx-text-edit"));
  require(single && multi, "TextInput editors unavailable");
  field->setProperty("placeholderText", QStringLiteral("Email"));
  single->setProperty("text", QStringLiteral("typed"));
  ViewStyle style;
  style.accessibilityHint = QStringLiteral("Work address");
  QString error;
  require(applyAccessibility(*field, AccessibilityHost::TextInput, style, error), "field semantics failed");
  auto* iface = only(fixture);  // Wrapper, inactive editor and placeholder are out of the tree.
  require(iface->object() == single && iface->role() == QAccessible::EditableText &&
          iface->text(QAccessible::Name) == QStringLiteral("Email") &&
          iface->text(QAccessible::Description) == style.accessibilityHint &&
          iface->text(QAccessible::Value) == QStringLiteral("typed"), "field name/description/value");
  require(iface->state().focusable && !iface->state().readOnly && !iface->state().passwordEdit,
          "field default state");
  single->forceActiveFocus();
  require(iface->state().focused == single->hasActiveFocus(), "field focus state");
  field->setProperty("readOnly", true);
  field->setProperty("echoMode", 2);  // TextInput.Password
  style.accessibilityLabel = QStringLiteral("Password");
  require(applyAccessibility(*field, AccessibilityHost::TextInput, style, error), "secure update failed");
  require(iface->state().readOnly && iface->state().passwordEdit &&
          iface->text(QAccessible::Value) != QStringLiteral("typed") &&
          iface->text(QAccessible::Name) == style.accessibilityLabel, "secure field leaked or lost state");
  field->setProperty("echoMode", 0);
  field->setProperty("readOnly", false);
  field->setProperty("multiline", true);
  style.accessibilityRole = QStringLiteral("search");
  require(applyAccessibility(*field, AccessibilityHost::TextInput, style, error), "multiline update failed");
  auto* edit = only(fixture);
  require(edit->object() == multi && edit->role() == QAccessible::EditableText && edit->state().multiLine &&
          edit->state().searchEdit, "multiline/search field");
}

void image() {
  Fixture fixture;
  auto* item = fixture.make("import QtQuick\nImage {}");
  ViewStyle style;
  QString error;
  require(applyAccessibility(*item, AccessibilityHost::Image, style, error) && fixture.tree()->childCount() == 0,
          "decorative image exposed");
  style.accessible = true;  // RN sets this, and the label, from `alt`.
  style.accessibilityLabel = QStringLiteral("Company logo");
  require(applyAccessibility(*item, AccessibilityHost::Image, style, error), "image semantics failed");
  auto* iface = only(fixture);
  require(iface->role() == QAccessible::Graphic && iface->text(QAccessible::Name) == style.accessibilityLabel,
          "image role/name");
}

void switchControl() {
  Fixture fixture;
  auto* item = fixture.make("import QtQuick\nItem { property bool value: true; property bool disabled: false }");
  ViewStyle style;
  style.accessibilityLabel = QStringLiteral("Wi-Fi");
  QString error;
  require(applyAccessibility(*item, AccessibilityHost::Switch, style, error), "switch semantics failed");
  auto* iface = only(fixture);
  require(iface->role() == QAccessible::Switch && iface->state().checkable && iface->state().checked &&
          iface->text(QAccessible::Name) == style.accessibilityLabel, "switch on");
  item->setProperty("value", false);
  require(applyAccessibility(*item, AccessibilityHost::Switch, style, error) && !iface->state().checked,
          "switch off");
  style.accessibilityRole = QStringLiteral("checkbox");
  style.accessibilityStateCheckable = true;
  style.accessibilityStateChecked = true;
  auto* box = fixture.make("import QtQuick\nItem {}");
  style.accessible = true;
  require(applyViewAccessibility(*box, style, error), "checkbox semantics failed");
  auto* checkbox = QAccessible::queryAccessibleInterface(box);
  require(checkbox->role() == QAccessible::CheckBox && checkbox->state().checked, "checkbox state");
}

void adjustable() {
  Fixture fixture;
  auto* item = fixture.make("import QtQuick\nItem {}");
  ViewStyle style;
  style.accessible = true;
  style.accessibilityLabel = QStringLiteral("Volume");
  style.accessibilityRole = QStringLiteral("adjustable");
  style.accessibilityValueMin = 0;
  style.accessibilityValueMax = 10;
  style.accessibilityValueNow = 4;
  QString error;
  require(applyViewAccessibility(*item, style, error), "adjustable semantics failed");
  auto* iface = only(fixture);
  auto* value = iface->valueInterface();
  require(iface->role() == QAccessible::Slider && value && value->currentValue().toInt() == 4 &&
          value->minimumValue().toInt() == 0 && value->maximumValue().toInt() == 10, "slider value");
  style.accessibilityRole = QStringLiteral("button");
  style.accessibilityStateExpanded = true;
  require(applyViewAccessibility(*item, style, error), "button update failed");
  require(iface->role() == QAccessible::Button && !iface->valueInterface() && !item->property("value").isValid() &&
          iface->state().expandable && iface->state().expanded, "value removed, expanded reported");
  style.accessibilityStateExpanded = false;
  require(applyViewAccessibility(*item, style, error) && iface->state().expandable && !iface->state().expanded,
          "collapsed");
}

void hiding() {
  Fixture fixture;
  QString error;
  auto* group = fixture.make("import QtQuick\nItem {}");
  ViewStyle groupStyle;
  groupStyle.accessible = true;
  groupStyle.accessibilityLabel = QStringLiteral("Backdrop");
  require(applyViewAccessibility(*group, groupStyle, error), "group semantics failed");
  auto* label = fixture.make("import QtQuick\nText {}");
  label->setParentItem(group);
  label->setProperty("accessibilityText", QStringLiteral("Behind the dialog"));
  require(applyAccessibility(*label, AccessibilityHost::Text, ViewStyle{}, error), "label semantics failed");
  require(fixture.tree()->childCount() == 1 && QAccessible::queryAccessibleInterface(group)->childCount() == 1,
          "label under group missing");
  // importantForAccessibility "no": the group leaves, its child is promoted.
  groupStyle.accessibilityHidden = true;
  require(applyViewAccessibility(*group, groupStyle, error) && fixture.tree()->childCount() == 1 &&
          fixture.tree()->child(0)->object() == label, "node-only hiding");
  // accessibilityElementsHidden / "no-hide-descendants": the subtree leaves.
  groupStyle.accessibilityHidesDescendants = true;
  require(applyViewAccessibility(*group, groupStyle, error) && fixture.tree()->childCount() == 0 &&
          !exposedAccessibilityNode(*label), "descendants of a hiding View stayed exposed");
  // A node applied while detached (Fabric applies props before it inserts)
  // takes the hiding when it is inserted.
  auto* late = fixture.make("import QtQuick\nText {}");
  late->setParentItem(nullptr);
  late->setProperty("accessibilityText", QStringLiteral("Late"));
  require(applyAccessibility(*late, AccessibilityHost::Text, ViewStyle{}, error) && exposedAccessibilityNode(*late) == late,
          "detached node not exposed");
  late->setParentItem(group);
  refreshAccessibilityExposure(*late);
  require(fixture.tree()->childCount() == 0 && !exposedAccessibilityNode(*late), "inserted node escaped hiding");
  // Lifting the hiding brings the group and both children back.
  groupStyle.accessibilityHidden = false;
  groupStyle.accessibilityHidesDescendants = false;
  require(applyViewAccessibility(*group, groupStyle, error) && fixture.tree()->childCount() == 1 &&
          QAccessible::queryAccessibleInterface(group)->childCount() == 2, "hiding was not lifted");
  // Moving a node out of a hiding subtree exposes it again.
  groupStyle.accessibilityHidesDescendants = true;
  require(applyViewAccessibility(*group, groupStyle, error) && !exposedAccessibilityNode(*late), "re-hide failed");
  late->setParentItem(fixture.root());
  refreshAccessibilityExposure(*late);
  require(exposedAccessibilityNode(*late) == late && fixture.tree()->childCount() == 1 &&
          fixture.tree()->child(0)->object() == late, "moved node stayed hidden");
}

void events() {
  Fixture fixture;
  const auto previous = QAccessible::installUpdateHandler(recordEvent);
  struct Restore {
    QAccessible::UpdateHandler handler;
    ~Restore() {
      QAccessible::installUpdateHandler(handler);
      QAccessible::setActive(false);
    }
  } restore{previous};
  auto* item = fixture.make("import QtQuick\nItem {}");
  ViewStyle style;
  style.accessible = true;
  style.accessibilityLabel = QStringLiteral("Settings");
  QString error;
  require(applyViewAccessibility(*item, style, error), "event target semantics failed");
  // No assistive technology client (always the case on QNX): events and
  // announcements are accepted and nothing is built or posted.
  QAccessible::setActive(false);
  recorded().clear();
  require(sendAccessibilityEvent(*item, QStringLiteral("focus"), error) &&
          sendAccessibilityEvent(*item, QStringLiteral("windowStateChange"), error) && recorded().empty(),
          "event posted with no assistive technology attached");
  announceForAccessibility(*item, QStringLiteral("Saved"), true);
  require(recorded().empty(), "announcement posted with no assistive technology attached");
  require(!sendAccessibilityEvent(*item, QStringLiteral("click"), error) && !error.isEmpty(),
          "Android-only event accepted while inactive");
  QAccessible::setActive(true);
  recorded().clear();
  require(sendAccessibilityEvent(*item, QStringLiteral("focus"), error) && recorded().size() == 1 &&
          recorded()[0].type == QAccessible::Focus && recorded()[0].object == item, "focus event");
  recorded().clear();
  require(sendAccessibilityEvent(*item, QStringLiteral("windowStateChange"), error) && recorded().size() == 1 &&
          recorded()[0].message == style.accessibilityLabel && !recorded()[0].assertive, "window state announcement");
  recorded().clear();
  require(!sendAccessibilityEvent(*item, QStringLiteral("click"), error) && !error.isEmpty() && recorded().empty(),
          "Android-only event accepted");
  announceForAccessibility(*item, QStringLiteral("Saved"), true);
  require(recorded().size() == 1 && recorded()[0].message == QStringLiteral("Saved") && recorded()[0].assertive,
          "assertive announcement");
  recorded().clear();
  auto* status = fixture.make("import QtQuick\nText {}");
  ViewStyle live;
  live.accessibilityLiveRegion = LiveRegion::Polite;
  status->setProperty("accessibilityText", QStringLiteral("Loading"));
  require(applyAccessibility(*status, AccessibilityHost::Text, live, error), "live region failed");
  require(recorded().empty(), "live region announced its first value");
  status->setProperty("accessibilityText", QStringLiteral("Loaded"));
  require(applyAccessibility(*status, AccessibilityHost::Text, live, error) && recorded().size() == 1 &&
          recorded()[0].message == QStringLiteral("Loaded") && !recorded()[0].assertive, "live region change");
  // Focus on a TextInput goes to its visible editor, the node in the tree.
  recorded().clear();
  auto* field = fixture.make(QByteArray(rnqnx::views::textInputQml()));
  auto* editor = field->findChild<QQuickItem*>(QStringLiteral("qnx-text-input"));
  require(editor && applyAccessibility(*field, AccessibilityHost::TextInput, ViewStyle{}, error), "field semantics failed");
  require(sendAccessibilityEvent(*field, QStringLiteral("focus"), error) && recorded().size() == 1 &&
          recorded()[0].object == editor, "TextInput focus did not target the editor");
  // A hidden node is out of the tree: its events and live changes post nothing.
  recorded().clear();
  style.accessibilityHidden = true;
  require(applyViewAccessibility(*item, style, error), "hide failed");
  require(sendAccessibilityEvent(*item, QStringLiteral("focus"), error) && recorded().empty(),
          "focus posted for a hidden node");
}
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  try {
    roleTable();
    text();
    textInput();
    image();
    switchControl();
    adjustable();
    hiding();
    events();
    std::cout << "RNQNX_ACCESSIBILITY_SEMANTICS_OK roles text text-input image switch value hiding events\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "RNQNX_ACCESSIBILITY_SEMANTICS_FAIL " << error.what() << '\n';
    return 1;
  }
}
