// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtAccessibilityEvents.h"

#include "react-native-qnx/fabric/QtViewAccessibility.h"

#include <QAccessible>
#include <QLatin1StringView>
#include <QQuickItem>
#include <QThread>

namespace rnqnx::fabric {
void announceForAccessibility(QObject& source, const QString& message, bool assertive) {
  // With no assistive technology client attached (QAccessible::isActive(),
  // qaccessible.cpp) nothing listens, and QNX never has one. Qt would still
  // hand the event to the platform backend, and resolving the source's
  // interface creates and caches one, so nothing is built at all.
  if (message.isEmpty() || !QAccessible::isActive() || QThread::currentThread() != source.thread()) return;
  QAccessibleAnnouncementEvent event(&source, message);
  event.setPoliteness(assertive ? QAccessible::AnnouncementPoliteness::Assertive
                                : QAccessible::AnnouncementPoliteness::Polite);
  QAccessible::updateAccessibility(&event);
}

bool sendAccessibilityEvent(QQuickItem& item, const QString& eventType, QString& error) {
  error.clear();
  if (QThread::currentThread() != item.thread()) {
    error = QStringLiteral("Accessibility event requires the item's Qt owner");
    return false;
  }
  const bool focus = eventType == QLatin1StringView("focus");
  if (!focus && eventType != QLatin1StringView("windowStateChange")) {
    error = QStringLiteral("Accessibility event type has no Qt equivalent: %1").arg(eventType);
    return false;
  }
  // Accepted with no one to tell: no assistive technology client, or a node
  // out of the tree (hidden, `accessible` false, or never applied). iOS drops
  // UIAccessibilityPostNotification the same way while VoiceOver is off.
  if (!QAccessible::isActive()) return true;
  QQuickItem* node = exposedAccessibilityNode(item);
  if (node == nullptr) return true;
  if (focus) {
    QAccessibleEvent event(node, QAccessible::Focus);
    QAccessible::updateAccessibility(&event);
    return true;
  }
  // windowStateChange: the name Qt reports, so an explicit label, a Text's own
  // text and a TextInput's placeholder are all covered.
  if (auto* iface = QAccessible::queryAccessibleInterface(node)) {
    announceForAccessibility(*node, iface->text(QAccessible::Name), false);
  }
  return true;
}
}  // namespace rnqnx::fabric
