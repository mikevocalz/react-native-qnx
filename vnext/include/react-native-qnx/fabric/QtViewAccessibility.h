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
// unless hidden. importantForAccessibility "no" hides the node itself;
// accessibilityElementsHidden and "no-hide-descendants" also hide every node
// the bridge wrote below it (Qt's Accessible.ignored alone would promote the
// children to the parent).
//
// Disabled and busy are metadata-only in React Native. Qt Quick derives
// `disabled` from item enablement and has no public `busy` setter, so RN
// metadata does not change native input enablement or the queried state.
// Must run on the item's Qt thread. On failure the node is left hidden.
bool applyAccessibility(QQuickItem& item, AccessibilityHost host, const ViewStyle& style, QString& error);

// Generic View only; kept for existing callers.
bool applyViewAccessibility(QQuickItem& item, const ViewStyle& style, QString& error);

// Re-reads ancestor hiding for `item` and its subtree after it is inserted
// under a new parent; Fabric applies props before it inserts. Walks the subtree
// only when the ancestor state changed. Must run on the item's Qt thread.
void refreshAccessibilityExposure(QQuickItem& item);

// The node that carries `item`'s semantics (the item, or a TextInput's visible
// editor) when it is in the tree; nullptr when hidden or never applied.
QQuickItem* exposedAccessibilityNode(QQuickItem& item);
}  // namespace rnqnx::fabric
