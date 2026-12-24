// SPDX-License-Identifier: MIT
#pragma once
#include <QAccessible>
#include <QString>
#include <cstdint>
#include <optional>
namespace rnqnx::fabric {
// The mounted Qt Quick component kinds that carry React Native accessibility
// semantics. Named by the QML type the mounting layer created, not by the
// Fabric component name, so a library mapped onto "View" behaves as a View.
enum class AccessibilityHost : std::uint8_t { View, Text, TextInput, Image, Switch, ScrollView, ActivityIndicator };

// nullopt for QML types that carry no semantics (Modal, SVG, extras).
std::optional<AccessibilityHost> accessibilityHostFor(const QString& qmlTypeName);

// The role a host reports when React Native names none.
QAccessible::Role defaultAccessibilityRole(AccessibilityHost host);

// Maps React Native's `role` (ARIA name; empty when Fabric's Role::None) and
// `accessibilityRole`. `role` wins when set, as on iOS and Android. Empty,
// "none" and "presentation" resolve to the host default. nullopt means a
// string React Native does not define: the caller hides the node.
// https://reactnative.dev/docs/accessibility#accessibilityrole
// https://reactnative.dev/docs/accessibility#role
std::optional<QAccessible::Role> accessibilityRoleFor(const QString& role, const QString& accessibilityRole,
                                                      AccessibilityHost host);

// True for roles whose Qt interface reads value/minimumValue/maximumValue
// (QAccessibleQuickItem::interface_cast, ValueInterface).
bool accessibilityRoleHasRangeValue(QAccessible::Role role);

// True when the RN role names a search field ("search", "searchbox").
bool accessibilityRoleIsSearch(const QString& role, const QString& accessibilityRole);
}  // namespace rnqnx::fabric
