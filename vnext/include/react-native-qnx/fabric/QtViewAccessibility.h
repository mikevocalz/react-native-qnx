#pragma once
#include "react-native-qnx/fabric/QtAccessibilityRoles.h"
#include <QString>
class QQuickItem;
namespace rnqnx::fabric {
struct ViewStyle;
// Maps React Native accessibility props onto Qt Quick's `Accessible` attached
// properties for one mounted item, so Qt's accessibility backends (AT-SPI on
// Linux, NSAccessibility on macOS) can query them. QNX ships no screen reader
// bridge for Qt; on QNX this exposes a queryable tree only. Does not wire RN
// accessibility actions (QtAccessibilityActivation does, for View only).
//
// Exposure: View, Image and ScrollView follow `accessible`, as on iOS. Text,
// TextInput, Switch and ActivityIndicator are native controls and stay exposed
// unless hidden (accessibilityElementsHidden or importantForAccessibility
// "no"/"no-hide-descendants"); hiding applies to the node itself.
//
// Disabled and busy are metadata-only in React Native. Qt Quick derives
// `disabled` from item enablement and has no public `busy` setter, so RN
// metadata does not change native input enablement or the queried state.
// Must run on the item's Qt thread. On failure the node is left hidden.
bool applyAccessibility(QQuickItem& item, AccessibilityHost host, const ViewStyle& style, QString& error);

// Generic View only; kept for existing callers.
bool applyViewAccessibility(QQuickItem& item, const ViewStyle& style, QString& error);
}  // namespace rnqnx::fabric
