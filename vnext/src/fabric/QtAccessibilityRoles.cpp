// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtAccessibilityRoles.h"

#include <QHash>
#include <QLatin1StringView>

namespace rnqnx::fabric {
namespace {
using Role = QAccessible::Role;

// Every `accessibilityRole` value React Native 0.88.1 defines
// (AccessibilityPrimitives.h AccessibilityRole, plus "dropdownlist"). Qt has
// no landmark, key or drawer roles, so the nearest container role is used.
const QHash<QString, Role>& accessibilityRoles() {
  static const QHash<QString, Role> roles{
      {QStringLiteral("button"), Role::Button},
      {QStringLiteral("dropdownlist"), Role::ComboBox},
      {QStringLiteral("togglebutton"), Role::Button},
      {QStringLiteral("link"), Role::Link},
      {QStringLiteral("search"), Role::EditableText},
      {QStringLiteral("image"), Role::Graphic},
      {QStringLiteral("keyboardkey"), Role::Button},
      {QStringLiteral("text"), Role::StaticText},
      {QStringLiteral("adjustable"), Role::Slider},
      {QStringLiteral("imagebutton"), Role::Button},
      {QStringLiteral("header"), Role::Heading},
      {QStringLiteral("summary"), Role::StaticText},
      {QStringLiteral("alert"), Role::AlertMessage},
      {QStringLiteral("checkbox"), Role::CheckBox},
      {QStringLiteral("combobox"), Role::ComboBox},
      {QStringLiteral("menu"), Role::PopupMenu},
      {QStringLiteral("menubar"), Role::MenuBar},
      {QStringLiteral("menuitem"), Role::MenuItem},
      {QStringLiteral("progressbar"), Role::ProgressBar},
      {QStringLiteral("radio"), Role::RadioButton},
      {QStringLiteral("radiogroup"), Role::Grouping},
      {QStringLiteral("scrollbar"), Role::ScrollBar},
      {QStringLiteral("spinbutton"), Role::SpinBox},
      {QStringLiteral("switch"), Role::Switch},
      {QStringLiteral("tab"), Role::PageTab},
      {QStringLiteral("tabbar"), Role::PageTabList},
      {QStringLiteral("tablist"), Role::PageTabList},
      {QStringLiteral("timer"), Role::Clock},
      {QStringLiteral("list"), Role::List},
      {QStringLiteral("toolbar"), Role::ToolBar},
      {QStringLiteral("grid"), Role::Table},
      {QStringLiteral("pager"), Role::Pane},
      {QStringLiteral("scrollview"), Role::Pane},
      {QStringLiteral("horizontalscrollview"), Role::Pane},
      {QStringLiteral("viewgroup"), Role::Grouping},
      {QStringLiteral("webview"), Role::WebDocument},
      {QStringLiteral("drawerlayout"), Role::Pane},
      {QStringLiteral("slidingdrawer"), Role::Pane},
      {QStringLiteral("iconmenu"), Role::PopupMenu},
  };
  return roles;
}

// Every `role` value of React Native 0.88.1's Role enum (WAI-ARIA names).
const QHash<QString, Role>& ariaRoles() {
  static const QHash<QString, Role> roles{
      {QStringLiteral("alert"), Role::AlertMessage},
      {QStringLiteral("alertdialog"), Role::Dialog},
      {QStringLiteral("application"), Role::Application},
      {QStringLiteral("article"), Role::Section},
      {QStringLiteral("banner"), Role::Section},
      {QStringLiteral("button"), Role::Button},
      {QStringLiteral("cell"), Role::Cell},
      {QStringLiteral("checkbox"), Role::CheckBox},
      {QStringLiteral("columnheader"), Role::ColumnHeader},
      {QStringLiteral("combobox"), Role::ComboBox},
      {QStringLiteral("complementary"), Role::ComplementaryContent},
      {QStringLiteral("contentinfo"), Role::Footer},
      {QStringLiteral("definition"), Role::Paragraph},
      {QStringLiteral("dialog"), Role::Dialog},
      {QStringLiteral("directory"), Role::List},
      {QStringLiteral("document"), Role::Document},
      {QStringLiteral("feed"), Role::List},
      {QStringLiteral("figure"), Role::Grouping},
      {QStringLiteral("form"), Role::Form},
      {QStringLiteral("grid"), Role::Table},
      {QStringLiteral("group"), Role::Grouping},
      {QStringLiteral("heading"), Role::Heading},
      {QStringLiteral("img"), Role::Graphic},
      {QStringLiteral("link"), Role::Link},
      {QStringLiteral("list"), Role::List},
      {QStringLiteral("listitem"), Role::ListItem},
      {QStringLiteral("log"), Role::Section},
      {QStringLiteral("main"), Role::Section},
      {QStringLiteral("marquee"), Role::Animation},
      {QStringLiteral("math"), Role::Equation},
      {QStringLiteral("menu"), Role::PopupMenu},
      {QStringLiteral("menubar"), Role::MenuBar},
      {QStringLiteral("menuitem"), Role::MenuItem},
      {QStringLiteral("meter"), Role::ProgressBar},
      {QStringLiteral("navigation"), Role::Section},
      {QStringLiteral("note"), Role::Note},
      {QStringLiteral("option"), Role::ListItem},
      {QStringLiteral("progressbar"), Role::ProgressBar},
      {QStringLiteral("radio"), Role::RadioButton},
      {QStringLiteral("radiogroup"), Role::Grouping},
      {QStringLiteral("region"), Role::Section},
      {QStringLiteral("row"), Role::Row},
      {QStringLiteral("rowgroup"), Role::Grouping},
      {QStringLiteral("rowheader"), Role::RowHeader},
      {QStringLiteral("scrollbar"), Role::ScrollBar},
      {QStringLiteral("searchbox"), Role::EditableText},
      {QStringLiteral("separator"), Role::Separator},
      {QStringLiteral("slider"), Role::Slider},
      {QStringLiteral("spinbutton"), Role::SpinBox},
      {QStringLiteral("status"), Role::StatusBar},
      {QStringLiteral("summary"), Role::Button},
      {QStringLiteral("switch"), Role::Switch},
      {QStringLiteral("tab"), Role::PageTab},
      {QStringLiteral("table"), Role::Table},
      {QStringLiteral("tablist"), Role::PageTabList},
      {QStringLiteral("tabpanel"), Role::Pane},
      {QStringLiteral("term"), Role::StaticText},
      {QStringLiteral("timer"), Role::Clock},
      {QStringLiteral("toolbar"), Role::ToolBar},
      {QStringLiteral("tooltip"), Role::ToolTip},
      {QStringLiteral("tree"), Role::Tree},
      {QStringLiteral("treegrid"), Role::Tree},
      {QStringLiteral("treeitem"), Role::TreeItem},
  };
  return roles;
}

bool namesHostDefault(const QString& role) {
  return role.isEmpty() || role == QLatin1StringView("none") || role == QLatin1StringView("presentation");
}
}  // namespace

std::optional<AccessibilityHost> accessibilityHostFor(const QString& qmlTypeName) {
  if (qmlTypeName == QLatin1StringView("View")) return AccessibilityHost::View;
  if (qmlTypeName == QLatin1StringView("Text")) return AccessibilityHost::Text;
  if (qmlTypeName == QLatin1StringView("TextInput")) return AccessibilityHost::TextInput;
  if (qmlTypeName == QLatin1StringView("Image")) return AccessibilityHost::Image;
  if (qmlTypeName == QLatin1StringView("Switch")) return AccessibilityHost::Switch;
  if (qmlTypeName == QLatin1StringView("ScrollView")) return AccessibilityHost::ScrollView;
  if (qmlTypeName == QLatin1StringView("ActivityIndicatorView")) return AccessibilityHost::ActivityIndicator;
  return std::nullopt;
}

QAccessible::Role defaultAccessibilityRole(AccessibilityHost host) {
  switch (host) {
    case AccessibilityHost::Text: return Role::StaticText;
    case AccessibilityHost::TextInput: return Role::EditableText;
    case AccessibilityHost::Image: return Role::Graphic;
    case AccessibilityHost::Switch: return Role::Switch;
    case AccessibilityHost::ActivityIndicator: return Role::ProgressBar;
    case AccessibilityHost::View:
    case AccessibilityHost::ScrollView: return Role::Client;
  }
  return Role::Client;
}

std::optional<QAccessible::Role> accessibilityRoleFor(const QString& role, const QString& accessibilityRole,
                                                      AccessibilityHost host) {
  if (!role.isEmpty() && !namesHostDefault(role)) {
    const auto found = ariaRoles().constFind(role);
    if (found == ariaRoles().constEnd()) return std::nullopt;
    return *found;
  }
  if (namesHostDefault(accessibilityRole)) return defaultAccessibilityRole(host);
  const auto found = accessibilityRoles().constFind(accessibilityRole);
  if (found == accessibilityRoles().constEnd()) return std::nullopt;
  return *found;
}

bool accessibilityRoleHasRangeValue(QAccessible::Role role) {
  return role == Role::Slider || role == Role::SpinBox || role == Role::Dial || role == Role::ScrollBar ||
         role == Role::ProgressBar;
}

bool accessibilityRoleIsSearch(const QString& role, const QString& accessibilityRole) {
  if (!role.isEmpty() && !namesHostDefault(role)) return role == QLatin1StringView("searchbox");
  return accessibilityRole == QLatin1StringView("search");
}
}  // namespace rnqnx::fabric
