// SPDX-License-Identifier: MIT
#pragma once

#include <jsinspector-modern/InspectorPackagerConnection.h>
#include <jsinspector-modern/WebSocketInterfaces.h>

#include <QAbstractSocket>
#include <QMetaObject>
#include <QUrl>

#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

class QObject;
class QWebSocket;

namespace rnqnx::runtime::inspector {

class InspectorQueue;

/// Metro's inspector proxy is addressed as http(s)://host:port/inspector/device
/// by React Native's own hosts (RCTInspectorDevServerHelper.mm,
/// DevServerHelper.kt). Qt WebSockets needs ws:// or wss://.
QUrl toWebSocketUrl(const QUrl& url);

/// jsinspector-modern's IWebSocket over QWebSocket.
///
/// Created, used and destroyed on the inspector thread. Delegate callbacks are
/// queued on that thread rather than made from inside a QWebSocket signal:
/// InspectorPackagerConnection destroys its socket from didClose and
/// didFailWithError, and a QWebSocket must not be deleted inside its own
/// emission. A callback still queued when this object goes away is dropped.
class QtInspectorWebSocket final
    : public facebook::react::jsinspector_modern::IWebSocket {
 public:
  QtInspectorWebSocket(
      const QUrl& url,
      std::weak_ptr<facebook::react::jsinspector_modern::IWebSocketDelegate> delegate,
      std::shared_ptr<InspectorQueue> queue,
      QObject& parent);
  /// Sends a close frame when connected (the IWebSocket contract), then
  /// releases the QWebSocket once the close finishes or a grace period ends.
  ~QtInspectorWebSocket() override;

  QtInspectorWebSocket(const QtInspectorWebSocket&) = delete;
  QtInspectorWebSocket& operator=(const QtInspectorWebSocket&) = delete;

  /// Safe from any thread: off the inspector thread the message is queued.
  void send(std::string_view message) override;

 private:
  using Event =
      std::function<void(facebook::react::jsinspector_modern::IWebSocketDelegate&)>;
  void notify(Event event);
  void sendNow(const std::string& message);
  /// Inspector thread. Reports didFailWithError unless the end was reported.
  void reportFailure(QAbstractSocket::SocketError error);

  std::shared_ptr<InspectorQueue> queue_;
  std::weak_ptr<facebook::react::jsinspector_modern::IWebSocketDelegate> delegate_;
  /// Liveness token for work queued by this object.
  std::shared_ptr<int> alive_{std::make_shared<int>(0)};
  /// Child of the inspector thread's context; never deleted inside its signal.
  QWebSocket* socket_;
  /// The slots that capture `this`, cut before it goes away.
  std::array<QMetaObject::Connection, 4> connections_;
  bool opened_{false};
  bool ended_{false};
};

/// InspectorPackagerConnectionDelegate for the inspector thread: Qt WebSockets
/// for the socket, the inspector queue plus QTimer for scheduled callbacks.
/// scheduleCallback is reached from the JavaScript thread too (a CDP response
/// leaving Hermes goes through RemoteConnection::onMessage), so it only ever
/// queues.
class QtInspectorPackagerDelegate final
    : public facebook::react::jsinspector_modern::InspectorPackagerConnectionDelegate {
 public:
  QtInspectorPackagerDelegate(std::shared_ptr<InspectorQueue> queue, QObject& context);

  std::unique_ptr<facebook::react::jsinspector_modern::IWebSocket> connectWebSocket(
      const std::string& url,
      std::weak_ptr<facebook::react::jsinspector_modern::IWebSocketDelegate> delegate)
      override;
  void scheduleCallback(
      std::function<void(void)> callback, std::chrono::milliseconds delayMs) override;

 private:
  std::shared_ptr<InspectorQueue> queue_;
  /// Lives on the inspector thread and outlives this delegate.
  QObject& context_;
};

}  // namespace rnqnx::runtime::inspector
