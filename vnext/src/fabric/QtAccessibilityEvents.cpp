#include "react-native-qnx/fabric/QtAccessibilityEvents.h"

#include <QAccessible>
#include <QLatin1StringView>
#include <QQuickItem>
#include <QThread>

namespace rnqnx::fabric {
void announceForAccessibility(QObject& source, const QString& message, bool assertive) {
  if (message.isEmpty() || QThread::currentThread() != source.thread()) return;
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
  if (eventType == QLatin1StringView("focus")) {
    QAccessibleEvent event(&item, QAccessible::Focus);
    QAccessible::updateAccessibility(&event);
    return true;
  }
  if (eventType == QLatin1StringView("windowStateChange")) {
    // Read the name Qt reports, so an explicit label and a Text's own text
    // are both covered. A node the bridge hides has its name cleared, so it
    // announces nothing.
    auto* iface = QAccessible::queryAccessibleInterface(&item);
    if (iface && !iface->text(QAccessible::Name).isEmpty()) {
      announceForAccessibility(item, iface->text(QAccessible::Name), false);
    }
    return true;
  }
  error = QStringLiteral("Accessibility event type has no Qt equivalent: %1").arg(eventType);
  return false;
}
}  // namespace rnqnx::fabric
