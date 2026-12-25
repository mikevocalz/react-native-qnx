// SPDX-License-Identifier: MIT
// Announcements need only QAccessible, not the view-semantics bridge, so the
// AccessibilityManager module can use them in every build with Qt
// accessibility. Declared in QtAccessibilityEvents.h.
#include "react-native-qnx/fabric/QtAccessibilityEvents.h"

#include <QAccessible>
#include <QObject>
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
}  // namespace rnqnx::fabric
