// SPDX-License-Identifier: MIT
#include "QtInspectorWebSocket.h"

#include "InspectorThread.h"

#include <QAbstractSocket>
#include <QNetworkRequest>
#include <QObject>
#include <QTimer>
#include <QWebSocket>

#include <cerrno>
#include <optional>
#include <utility>

namespace rnqnx::runtime::inspector {
namespace {

namespace jsinspector = facebook::react::jsinspector_modern;

/// How long a closing socket may take to finish its close handshake before it
/// is released anyway.
constexpr int kCloseGraceMs = 1000;

/// errno for the Qt socket errors InspectorPackagerConnection reads. It does
/// not log ECONNREFUSED, which is the normal state while Metro is not running.
std::optional<int> posixCodeFor(QAbstractSocket::SocketError error) {
  switch (error) {
    case QAbstractSocket::ConnectionRefusedError:
      return ECONNREFUSED;
    case QAbstractSocket::RemoteHostClosedError:
      return ECONNRESET;
    case QAbstractSocket::SocketTimeoutError:
      return ETIMEDOUT;
    case QAbstractSocket::NetworkError:
      return ENETUNREACH;
    default:
      return std::nullopt;
  }
}

}  // namespace

QUrl toWebSocketUrl(const QUrl& url) {
  QUrl socketUrl = url;
  if (socketUrl.scheme() == QLatin1String("http")) socketUrl.setScheme(QStringLiteral("ws"));
  if (socketUrl.scheme() == QLatin1String("https")) socketUrl.setScheme(QStringLiteral("wss"));
  return socketUrl;
}

QtInspectorWebSocket::QtInspectorWebSocket(
    const QUrl& url,
    std::weak_ptr<jsinspector::IWebSocketDelegate> delegate,
    std::shared_ptr<InspectorQueue> queue,
    QObject& parent)
    : queue_(std::move(queue)),
      delegate_(std::move(delegate)),
      socket_(new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, &parent)) {
  // Slots only queue a delegate call; none of them can destroy this object.
  // The socket ends exactly once for the delegate: didClose when it had
  // opened, didFailWithError otherwise ("The call is not required if
  // didFailWithError was called instead", WebSocketInterfaces.h). Qt may
  // report a refused or failed handshake as `disconnected` before
  // `errorOccurred`, so whichever comes first decides.
  connections_[0] = QObject::connect(socket_, &QWebSocket::connected, socket_, [this]() {
    opened_ = true;
    notify([](jsinspector::IWebSocketDelegate& delegate) { delegate.didOpen(); });
  });
  connections_[1] = QObject::connect(socket_, &QWebSocket::textMessageReceived, socket_,
                   [this](const QString& text) {
    notify([message = text.toStdString()](jsinspector::IWebSocketDelegate& delegate) {
      delegate.didReceiveMessage(message);
    });
  });
  connections_[2] = QObject::connect(socket_, &QWebSocket::errorOccurred, socket_,
                   [this](QAbstractSocket::SocketError error) { reportFailure(error); });
  connections_[3] = QObject::connect(socket_, &QWebSocket::disconnected, socket_, [this]() {
    if (!opened_) {
      reportFailure(socket_->error());
      return;
    }
    if (ended_) return;
    ended_ = true;
    notify([](jsinspector::IWebSocketDelegate& delegate) { delegate.didClose(); });
  });
  socket_->open(QNetworkRequest(toWebSocketUrl(url)));
}

QtInspectorWebSocket::~QtInspectorWebSocket() {
  // Work this object queued must not run any more, and no slot may reach it.
  alive_.reset();
  for (const auto& connection : connections_) QObject::disconnect(connection);
  if (socket_->state() == QAbstractSocket::ConnectedState) {
    // "If still connected when destroyed, the socket MUST automatically send an
    // 'end of session' message and disconnect." (WebSocketInterfaces.h)
    socket_->close(QWebSocketProtocol::CloseCodeNormal, QStringLiteral("end of session"));
    QObject::connect(socket_, &QWebSocket::disconnected, socket_, &QObject::deleteLater);
    QTimer::singleShot(kCloseGraceMs, socket_, &QObject::deleteLater);
  } else {
    socket_->abort();
    socket_->deleteLater();
  }
}

void QtInspectorWebSocket::reportFailure(QAbstractSocket::SocketError error) {
  if (ended_) return;
  ended_ = true;
  notify([code = posixCodeFor(error), text = socket_->errorString().toStdString()](
             jsinspector::IWebSocketDelegate& delegate) { delegate.didFailWithError(code, text); });
}

void QtInspectorWebSocket::send(std::string_view message) {
  if (queue_->isCurrent()) {
    sendNow(std::string(message));
    return;
  }
  queue_->post([alive = std::weak_ptr<int>(alive_), this, text = std::string(message)]() {
    if (alive.expired()) return;
    sendNow(text);
  });
}

void QtInspectorWebSocket::sendNow(const std::string& message) {
  if (socket_->state() != QAbstractSocket::ConnectedState) {
    // InspectorPackagerConnection only sends after didOpen; a message racing a
    // disconnect is dropped, as React Native's own adapters do.
    return;
  }
  socket_->sendTextMessage(QString::fromUtf8(message.data(), static_cast<qsizetype>(message.size())));
}

void QtInspectorWebSocket::notify(Event event) {
  queue_->post([alive = std::weak_ptr<int>(alive_), delegate = delegate_,
                event = std::move(event)]() {
    if (alive.expired()) return;
    if (const auto target = delegate.lock()) {
      // May destroy this socket object; nothing below touches it.
      event(*target);
    }
  });
}

QtInspectorPackagerDelegate::QtInspectorPackagerDelegate(
    std::shared_ptr<InspectorQueue> queue, QObject& context)
    : queue_(std::move(queue)), context_(context) {}

std::unique_ptr<jsinspector::IWebSocket> QtInspectorPackagerDelegate::connectWebSocket(
    const std::string& url, std::weak_ptr<jsinspector::IWebSocketDelegate> delegate) {
  return std::make_unique<QtInspectorWebSocket>(
      QUrl(QString::fromStdString(url)), std::move(delegate), queue_, context_);
}

void QtInspectorPackagerDelegate::scheduleCallback(
    std::function<void(void)> callback, std::chrono::milliseconds delayMs) {
  // A callback may be dropped when the inspector is shutting down; the
  // interface allows it (InspectorPackagerConnection.h).
  queue_->post([context = &context_, callback = std::move(callback), delayMs]() mutable {
    if (delayMs.count() <= 0) {
      callback();
      return;
    }
    QTimer::singleShot(delayMs, context, std::move(callback));
  });
}

}  // namespace rnqnx::runtime::inspector
