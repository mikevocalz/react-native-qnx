// SPDX-License-Identifier: MIT
// React Native DevTools support without Metro and without a JavaScript
// runtime: a QWebSocketServer plays Metro's inspector proxy
// (@react-native/dev-middleware inspector-proxy/Device.js speaks the same
// messages), and jsinspector-modern's real InspectorPackagerConnection and
// HostTarget run behind QnxInspector. Covers the device URL and id, getPages,
// connect/disconnect, CDP round trips handled by the HostTarget
// (ReactNativeApplication.enable, Page.reload, Overlay.setPausedInDebuggerMessage),
// honest errors for what this host does not implement, reconnecting after the
// proxy drops the socket, teardown with a session open, and QtInspectorWebSocket
// on its own.
#include "react-native-qnx/runtime/QnxInspector.h"

#include "InspectorThread.h"
#include "QtInspectorWebSocket.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QUrlQuery>
#include <QWebSocket>
#include <QWebSocketServer>

#include <atomic>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

using rnqnx::runtime::QnxInspector;
namespace jsinspector = facebook::react::jsinspector_modern;

void check(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

/// Runs the event loop until `condition` holds or `ms` pass.
bool waitFor(const std::function<bool()>& condition, int ms = 5000) {
  QElapsedTimer timer;
  timer.start();
  while (!condition() && timer.elapsed() < ms) {
    QEventLoop loop;
    QTimer::singleShot(5, &loop, &QEventLoop::quit);
    loop.exec();
  }
  return condition();
}

QJsonObject parse(const QString& text) {
  return QJsonDocument::fromJson(text.toUtf8()).object();
}

/// Metro's inspector proxy, as far as the device side sees it.
class FakeProxy {
 public:
  FakeProxy() : server_(QStringLiteral("fake-inspector-proxy"), QWebSocketServer::NonSecureMode) {
    check(server_.listen(QHostAddress::LocalHost, 0), "proxy listens");
    QObject::connect(&server_, &QWebSocketServer::newConnection, &server_, [this] {
      while (auto* socket = server_.nextPendingConnection()) {
        socket->setParent(&server_);
        ++connections_;
        lastRequest_ = socket->requestUrl();
        device_ = socket;
        QObject::connect(socket, &QWebSocket::textMessageReceived, socket,
                         [this](const QString& text) { received_.push_back(parse(text)); });
        QObject::connect(socket, &QWebSocket::disconnected, socket, [this, socket] {
          if (device_ == socket) device_ = nullptr;
          socket->deleteLater();
        });
      }
    });
  }

  QUrl serverUrl() const {
    return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server_.serverPort()));
  }
  bool hasDevice() const { return device_ != nullptr; }
  int connections() const { return connections_; }
  const QUrl& lastRequest() const { return lastRequest_; }

  void send(const QJsonObject& message) {
    check(device_ != nullptr, "device connected before send");
    device_->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
  }
  void dropDevice() {
    check(device_ != nullptr, "device connected before drop");
    device_->close();
  }

  /// The first message matching `predicate` received so far, removed.
  std::optional<QJsonObject> take(const std::function<bool(const QJsonObject&)>& predicate) {
    for (auto it = received_.begin(); it != received_.end(); ++it) {
      if (predicate(*it)) {
        auto message = *it;
        received_.erase(it);
        return message;
      }
    }
    return std::nullopt;
  }
  QJsonObject waitTake(const std::function<bool(const QJsonObject&)>& predicate, const char* what) {
    std::optional<QJsonObject> found;
    waitFor([&] {
      if (!found) found = take(predicate);
      return found.has_value();
    });
    check(found.has_value(), what);
    return *found;
  }

  /// A CDP message wrapped for one session, as the proxy forwards it.
  void sendCdp(const QString& pageId, const QString& sessionId, const QJsonObject& cdp) {
    send(QJsonObject{{QStringLiteral("event"), QStringLiteral("wrappedEvent")},
                     {QStringLiteral("payload"),
                      QJsonObject{{QStringLiteral("pageId"), pageId},
                                  {QStringLiteral("sessionId"), sessionId},
                                  {QStringLiteral("wrappedEvent"),
                                   QString::fromUtf8(QJsonDocument(cdp).toJson(
                                       QJsonDocument::Compact))}}}});
  }
  /// The next CDP message from the device for `sessionId` matching `predicate`.
  QJsonObject waitCdp(const QString& sessionId, const std::function<bool(const QJsonObject&)>& predicate,
                      const char* what) {
    const auto wrapped = waitTake(
        [&](const QJsonObject& message) {
          if (message.value(QStringLiteral("event")).toString() != QLatin1String("wrappedEvent")) {
            return false;
          }
          const auto payload = message.value(QStringLiteral("payload")).toObject();
          return payload.value(QStringLiteral("sessionId")).toString() == sessionId &&
              predicate(parse(payload.value(QStringLiteral("wrappedEvent")).toString()));
        },
        what);
    return parse(wrapped.value(QStringLiteral("payload")).toObject()
                     .value(QStringLiteral("wrappedEvent")).toString());
  }

  void sessionEvent(const char* event, const QString& pageId, const QString& sessionId) {
    send(QJsonObject{{QStringLiteral("event"), QString::fromLatin1(event)},
                     {QStringLiteral("payload"),
                      QJsonObject{{QStringLiteral("pageId"), pageId},
                                  {QStringLiteral("sessionId"), sessionId}}}});
  }

  void close() { server_.close(); }

 private:
  QWebSocketServer server_;
  QWebSocket* device_{nullptr};
  QUrl lastRequest_;
  int connections_{0};
  std::vector<QJsonObject> received_;
};

std::function<bool(const QJsonObject&)> cdpId(int id) {
  return [id](const QJsonObject& message) { return message.value(QStringLiteral("id")).toInt(-1) == id; };
}

std::function<bool(const QJsonObject&)> cdpMethod(const char* method) {
  return [method](const QJsonObject& message) {
    return message.value(QStringLiteral("method")).toString() == QLatin1String(method);
  };
}

void testDeviceUrlAndId() {
  const QString id = QnxInspector::deviceIdFor(QStringLiteral("com.example.app"));
  check(id.size() == 64, "device id is a SHA-256 in hex");
  check(id == QnxInspector::deviceIdFor(QStringLiteral("com.example.app")), "device id is stable");
  check(id != QnxInspector::deviceIdFor(QStringLiteral("com.example.other")), "device id differs per app");

  const QUrl url = QnxInspector::deviceUrlFor(QUrl(QStringLiteral("http://10.0.0.2:8081")),
                                              QStringLiteral("my host"),
                                              QStringLiteral("com.example.app"), id);
  check(url.scheme() == QLatin1String("http") && url.host() == QLatin1String("10.0.0.2") &&
            url.port() == 8081 && url.path() == QLatin1String("/inspector/device"),
        "device URL addresses the inspector proxy");
  const QUrlQuery query(url);
  check(query.queryItemValue(QStringLiteral("name")) == QLatin1String("my host") &&
            query.queryItemValue(QStringLiteral("app")) == QLatin1String("com.example.app") &&
            query.queryItemValue(QStringLiteral("device")) == id &&
            query.queryItemValue(QStringLiteral("profiling")) == QLatin1String("false"),
        "device URL carries name, app, device and profiling");

  check(rnqnx::runtime::inspector::toWebSocketUrl(QUrl(QStringLiteral("https://h:1/p"))).scheme() ==
            QLatin1String("wss"),
        "https becomes wss");
}

void testOptionsAreValidated() {
  QnxInspector::Options bad;
  bad.server = QUrl(QStringLiteral("ftp://127.0.0.1:1"));
  bad.appId = QStringLiteral("com.example.app");
  bool threw = false;
  try {
    QnxInspector inspector(bad);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  check(threw, "a non-http server is rejected");
  bad.server = QUrl(QStringLiteral("http://127.0.0.1:1"));
  bad.appId.clear();
  threw = false;
  try {
    QnxInspector inspector(bad);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  check(threw, "an empty app id is rejected");
}

void testWithProxy() {
  FakeProxy proxy;
  int reloads = 0;
  bool reloadOnGuiThread = false;
  std::vector<std::optional<QString>> pausedMessages;
  const auto guiThread = std::this_thread::get_id();

  QnxInspector::Options options;
  options.server = proxy.serverUrl();
  options.appId = QStringLiteral("com.example.devtools");
  options.appName = QStringLiteral("DevTools Test");
  options.deviceName = QStringLiteral("test-device");
  options.onReload = [&] {
    ++reloads;
    reloadOnGuiThread = std::this_thread::get_id() == guiThread;
  };
  options.onPausedMessage = [&](const std::optional<QString>& message) {
    pausedMessages.push_back(message);
  };

  auto inspector = std::make_unique<QnxInspector>(options);
  const QString pageId = QString::number(inspector->pageId());
  check(inspector->pageId() >= 0, "page registered");

  {
    bool threw = false;
    try {
      QnxInspector second(options);
    } catch (const std::logic_error&) {
      threw = true;
    }
    check(threw, "only one QnxInspector at a time");
  }

  check(waitFor([&] { return proxy.hasDevice(); }), "device connects to the proxy");
  check(proxy.lastRequest().path() == QLatin1String("/inspector/device"), "device path");
  check(QUrlQuery(proxy.lastRequest()).queryItemValue(QStringLiteral("device")) ==
            inspector->deviceId(),
        "device id in the request");

  // getPages: the proxy's poll, answered with this one page.
  proxy.send(QJsonObject{{QStringLiteral("event"), QStringLiteral("getPages")}});
  const auto pages = proxy.waitTake(
      [](const QJsonObject& m) { return m.value(QStringLiteral("event")).toString() == QLatin1String("getPages"); },
      "getPages reply");
  const auto list = pages.value(QStringLiteral("payload")).toArray();
  check(list.size() == 1, "one page");
  const auto page = list.at(0).toObject();
  check(page.value(QStringLiteral("id")).toString() == pageId, "page id");
  check(page.value(QStringLiteral("app")).toString() == QLatin1String("com.example.devtools"), "page app");
  check(page.value(QStringLiteral("title")).toString() ==
            QLatin1String("com.example.devtools (test-device)"),
        "page title");
  check(page.value(QStringLiteral("description")).toString() ==
            QLatin1String("React Native Bridgeless [C++ connection]"),
        "page description");
  const auto capabilities = page.value(QStringLiteral("capabilities")).toObject();
  check(capabilities.value(QStringLiteral("nativePageReloads")).toBool(), "reload capability");
  check(!capabilities.value(QStringLiteral("nativeSourceCodeFetching")).toBool(true),
        "no native source fetching");

  // A DevTools session through the HostTarget.
  const QString session = QStringLiteral("session-1");
  proxy.sessionEvent("connect", pageId, session);
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 1},
                            {QStringLiteral("method"), QStringLiteral("ReactNativeApplication.enable")}});
  const auto metadata = proxy.waitCdp(session, cdpMethod("ReactNativeApplication.metadataUpdated"),
                                      "metadataUpdated");
  const auto params = metadata.value(QStringLiteral("params")).toObject();
  check(params.value(QStringLiteral("appDisplayName")).toString() == QLatin1String("DevTools Test"),
        "metadata app name");
  check(params.value(QStringLiteral("appIdentifier")).toString() ==
            QLatin1String("com.example.devtools"),
        "metadata app id");
  check(params.value(QStringLiteral("platform")).toString() == QLatin1String("qnx"), "metadata platform");
  check(params.value(QStringLiteral("deviceName")).toString() == QLatin1String("test-device"),
        "metadata device");
  check(params.value(QStringLiteral("integrationName")).toString() ==
            QLatin1String("Qt Bridgeless (QtReactHost)"),
        "metadata integration");
  proxy.waitCdp(session, cdpId(1), "ReactNativeApplication.enable result");

  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 2}, {QStringLiteral("method"), QStringLiteral("Page.reload")}});
  check(proxy.waitCdp(session, cdpId(2), "Page.reload result").contains(QStringLiteral("result")),
        "Page.reload succeeds");
  check(waitFor([&] { return reloads == 1; }), "onReload called once");
  check(reloadOnGuiThread, "onReload runs on the GUI thread");

  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 3},
                            {QStringLiteral("method"), QStringLiteral("Overlay.setPausedInDebuggerMessage")},
                            {QStringLiteral("params"),
                             QJsonObject{{QStringLiteral("message"), QStringLiteral("Paused in debugger")}}}});
  proxy.waitCdp(session, cdpId(3), "overlay show result");
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 4},
                            {QStringLiteral("method"), QStringLiteral("Overlay.setPausedInDebuggerMessage")}});
  proxy.waitCdp(session, cdpId(4), "overlay hide result");
  check(waitFor([&] { return pausedMessages.size() == 2; }), "two overlay changes");
  check(pausedMessages[0] == QStringLiteral("Paused in debugger") && !pausedMessages[1].has_value(),
        "overlay shown then hidden");

  // What this host does not implement is an error, not silence.
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 5},
                            {QStringLiteral("method"), QStringLiteral("Network.loadNetworkResource")},
                            {QStringLiteral("params"),
                             QJsonObject{{QStringLiteral("url"), QStringLiteral("http://127.0.0.1/x.map")}}}});
  check(proxy.waitCdp(session, cdpId(5), "loadNetworkResource reply").contains(QStringLiteral("error")),
        "loadNetworkResource reports an error");
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 6}, {QStringLiteral("method"), QStringLiteral("Nope.nothing")}});
  check(proxy.waitCdp(session, cdpId(6), "unknown method reply")
                .value(QStringLiteral("error")).toObject()
                .value(QStringLiteral("code")).toInt() == -32601,
        "unknown method is MethodNotFound");

  // Malformed input from the proxy is dropped without taking anything down.
  proxy.send(QJsonObject{{QStringLiteral("event"), QStringLiteral("wrappedEvent")}});
  proxy.sendCdp(pageId, session, QJsonObject{{QStringLiteral("method"), 7}});
  proxy.sendCdp(QStringLiteral("999999"), session,
                QJsonObject{{QStringLiteral("id"), 7}, {QStringLiteral("method"), QStringLiteral("Page.reload")}});
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 8}, {QStringLiteral("method"), QStringLiteral("Page.reload")}});
  proxy.waitCdp(session, cdpId(8), "session still answers after bad input");
  check(waitFor([&] { return reloads == 2; }), "only the valid reload reached the host");

  // The proxy ends the session: nothing more is answered for it.
  proxy.sessionEvent("disconnect", pageId, session);
  proxy.sendCdp(pageId, session,
                QJsonObject{{QStringLiteral("id"), 9}, {QStringLiteral("method"), QStringLiteral("Page.reload")}});
  waitFor([] { return false; }, 300);
  check(!proxy.take(cdpId(9)).has_value() && reloads == 2, "a closed session is not answered");

  // Metro restarts: the device reconnects on its own (2 s back-off).
  const int before = proxy.connections();
  proxy.dropDevice();
  check(waitFor([&] { return proxy.connections() > before && proxy.hasDevice(); }, 8000),
        "device reconnects after the proxy drops it");

  // Teardown with a session open: the proxy sees the device go.
  const QString session2 = QStringLiteral("session-2");
  proxy.sessionEvent("connect", pageId, session2);
  proxy.sendCdp(pageId, session2,
                QJsonObject{{QStringLiteral("id"), 10},
                            {QStringLiteral("method"), QStringLiteral("ReactNativeApplication.enable")}});
  proxy.waitCdp(session2, cdpId(10), "second session answers");
  inspector.reset();
  check(waitFor([&] { return !proxy.hasDevice(); }), "device disconnects on teardown");

  // The singleton is free again, and the old page is gone.
  options.onReload = nullptr;
  options.onPausedMessage = nullptr;
  auto next = std::make_unique<QnxInspector>(options);
  check(next->pageId() != pageId.toInt(), "a new page id");
  check(waitFor([&] { return proxy.hasDevice(); }), "new inspector connects");
  proxy.send(QJsonObject{{QStringLiteral("event"), QStringLiteral("getPages")}});
  const auto pagesAgain = proxy.waitTake(
      [](const QJsonObject& m) { return m.value(QStringLiteral("event")).toString() == QLatin1String("getPages"); },
      "second getPages");
  const auto listAgain = pagesAgain.value(QStringLiteral("payload")).toArray();
  check(listAgain.size() == 1 &&
            listAgain.at(0).toObject().value(QStringLiteral("id")).toString() ==
                QString::number(next->pageId()),
        "only the new page is listed");
  next.reset();
}

void testNoMetro() {
  // Nothing listens: the inspector keeps retrying and is destroyed promptly
  // with a reconnect pending.
  QnxInspector::Options options;
  {
    QWebSocketServer probe(QStringLiteral("port"), QWebSocketServer::NonSecureMode);
    check(probe.listen(QHostAddress::LocalHost, 0), "probe listens");
    options.server = QUrl(QStringLiteral("http://127.0.0.1:%1").arg(probe.serverPort()));
  }
  options.appId = QStringLiteral("com.example.nometro");
  auto inspector = std::make_unique<QnxInspector>(options);
  waitFor([] { return false; }, 300);
  QElapsedTimer timer;
  timer.start();
  inspector.reset();
  check(timer.elapsed() < 2000, "teardown does not wait for the reconnect delay");
}

/// IWebSocketDelegate that records what it hears and on which thread.
class RecordingDelegate final : public jsinspector::IWebSocketDelegate {
 public:
  void didFailWithError(std::optional<int> posixCode, std::string error) override {
    record("fail:" + std::to_string(posixCode.value_or(0)) + ":" + error);
  }
  void didReceiveMessage(std::string_view message) override { record("message:" + std::string(message)); }
  void didOpen() override { record("open"); }
  void didClose() override { record("close"); }

  std::vector<std::string> events() {
    std::lock_guard lock(mutex_);
    return events_;
  }
  bool allOn(std::thread::id thread) {
    std::lock_guard lock(mutex_);
    for (const auto& id : threads_) {
      if (id != thread) return false;
    }
    return true;
  }

 private:
  void record(std::string event) {
    std::lock_guard lock(mutex_);
    events_.push_back(std::move(event));
    threads_.push_back(std::this_thread::get_id());
  }
  std::mutex mutex_;
  std::vector<std::string> events_;
  std::vector<std::thread::id> threads_;
};

bool hasEvent(RecordingDelegate& delegate, const std::string& event) {
  for (const auto& e : delegate.events()) {
    if (e == event) return true;
  }
  return false;
}

void testWebSocketAdapter() {
  QWebSocketServer server(QStringLiteral("echo"), QWebSocketServer::NonSecureMode);
  check(server.listen(QHostAddress::LocalHost, 0), "echo listens");
  QWebSocket* peer = nullptr;
  std::vector<QString> fromDevice;
  QObject::connect(&server, &QWebSocketServer::newConnection, &server, [&] {
    peer = server.nextPendingConnection();
    peer->setParent(&server);
    QObject::connect(peer, &QWebSocket::textMessageReceived, peer,
                     [&](const QString& text) { fromDevice.push_back(text); });
  });
  const std::string url = QStringLiteral("http://127.0.0.1:%1/inspector/device")
                              .arg(server.serverPort()).toStdString();

  rnqnx::runtime::inspector::InspectorThread thread;
  std::thread::id inspectorThreadId;
  thread.call([&] { inspectorThreadId = std::this_thread::get_id(); });
  auto delegate = std::make_shared<RecordingDelegate>();
  std::unique_ptr<rnqnx::runtime::inspector::QtInspectorPackagerDelegate> packager;
  std::unique_ptr<jsinspector::IWebSocket> socket;
  thread.call([&] {
    packager = std::make_unique<rnqnx::runtime::inspector::QtInspectorPackagerDelegate>(
        thread.queue(), thread.context());
    socket = packager->connectWebSocket(url, delegate);
  });
  check(waitFor([&] { return hasEvent(*delegate, "open") && peer != nullptr; }), "socket opens");

  // send() from a thread that is neither the GUI nor the inspector thread.
  std::thread foreign([&] { socket->send("from another thread"); });
  foreign.join();
  check(waitFor([&] { return !fromDevice.empty(); }), "foreign-thread send delivered");
  check(fromDevice.front() == QLatin1String("from another thread"), "message intact");

  peer->sendTextMessage(QStringLiteral("hello"));
  check(waitFor([&] { return hasEvent(*delegate, "message:hello"); }), "message delivered");

  // scheduleCallback: immediate and delayed, from a foreign thread, on the
  // inspector thread.
  std::atomic<int> scheduled{0};
  std::atomic<bool> scheduledOnInspector{true};
  std::thread scheduler([&] {
    for (const int delay : {0, 20}) {
      packager->scheduleCallback(
          [&] {
            if (std::this_thread::get_id() != inspectorThreadId) scheduledOnInspector = false;
            ++scheduled;
          },
          std::chrono::milliseconds(delay));
    }
  });
  scheduler.join();
  check(waitFor([&] { return scheduled == 2; }), "scheduled callbacks run");
  check(scheduledOnInspector, "scheduled callbacks run on the inspector thread");

  peer->close();
  check(waitFor([&] { return hasEvent(*delegate, "close"); }), "close delivered");
  check(delegate->allOn(inspectorThreadId), "delegate called only on the inspector thread");

  // A socket destroyed with notifications still queued never reaches its
  // delegate afterwards.
  auto quiet = std::make_shared<RecordingDelegate>();
  thread.call([&] {
    socket = packager->connectWebSocket(url, quiet);
    socket.reset();
  });
  waitFor([] { return false; }, 300);
  check(quiet->events().empty(), "no callback after the socket is destroyed");

  // A delegate that is gone is not called.
  {
    auto gone = std::make_shared<RecordingDelegate>();
    thread.call([&] { socket = packager->connectWebSocket(url, gone); });
  }
  waitFor([] { return false; }, 300);
  thread.call([&] {
    socket.reset();
    packager.reset();
  });

  // Refused connection: didFailWithError with ECONNREFUSED, once.
  server.close();
  auto refused = std::make_shared<RecordingDelegate>();
  auto packager2 = std::unique_ptr<rnqnx::runtime::inspector::QtInspectorPackagerDelegate>();
  thread.call([&] {
    packager2 = std::make_unique<rnqnx::runtime::inspector::QtInspectorPackagerDelegate>(
        thread.queue(), thread.context());
    socket = packager2->connectWebSocket(url, refused);
  });
  check(waitFor([&] { return !refused->events().empty(); }), "refusal reported");
  waitFor([] { return false; }, 200);
  const auto events = refused->events();
  check(events.size() == 1 && events.front().rfind("fail:", 0) == 0, "one failure, no close after it");
  thread.call([&] {
    socket.reset();
    packager2.reset();
  });
  // The thread joins with sockets and timers still parented to its context;
  // they are deleted on the inspector thread.
}

}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  testDeviceUrlAndId();
  testOptionsAreValidated();
  testWebSocketAdapter();
  testWithProxy();
  testNoMetro();
  std::cout << "RNQNX_INSPECTOR_HOST_TEST_OK\n";
  return 0;
}
