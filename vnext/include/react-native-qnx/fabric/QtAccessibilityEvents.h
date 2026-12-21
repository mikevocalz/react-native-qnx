#pragma once
#include <QString>
class QObject;
class QQuickItem;
namespace rnqnx::fabric {
// Posts a QAccessibleAnnouncementEvent (Qt 6.8+) for `source`: what
// AccessibilityInfo.announceForAccessibility and live regions ask for. Qt's
// backend decides delivery; with no assistive technology attached Qt drops it.
// Must run on `source`'s thread.
void announceForAccessibility(QObject& source, const QString& message, bool assertive);

// Maps React Native's sendAccessibilityEvent types
// (https://reactnative.dev/docs/accessibilityinfo#sendaccessibilityevent):
// "focus" posts QAccessible::Focus, "windowStateChange" announces the node's
// accessible name, as Android's TYPE_WINDOW_STATE_CHANGED reads the pane.
// "click" and "viewHoverEnter" are Android-only events with no Qt equivalent;
// they return false with `error` set. Must run on the item's thread.
bool sendAccessibilityEvent(QQuickItem& item, const QString& eventType, QString& error);
}  // namespace rnqnx::fabric
