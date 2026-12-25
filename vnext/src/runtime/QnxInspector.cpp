// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/QnxInspector.h"

#include "QnxInspectorImpl.h"
#include "QtInspectorWebSocket.h"

#include <jsinspector-modern/InspectorInterfaces.h>
#include <jsinspector-modern/InspectorPackagerConnection.h>

#include <QCryptographicHash>
#include <QSysInfo>
#include <QUrlQuery>

#include <atomic>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <utility>

namespace rnqnx::runtime {
namespace {

namespace jsinspector = facebook::react::jsinspector_modern;

/// The description both of React Native's own hosts give their page
/// (RCTHost.mm and JReactHostInspectorTarget.cpp, addPage). Metro shows it as
/// `<description> [C++ connection]`.
constexpr const char* kPageDescription = "React Native Bridgeless";
/// RCTHost.mm reports "<os> Bridgeless (RCTHost)".
constexpr const char* kIntegrationName = "Qt Bridgeless (QtReactHost)";

QString orDefault(const QString& value, const QString& fallback) {
  return value.isEmpty() ? fallback : value;
}

std::optional<std::string> stdString(const QString& value) {
  if (value.isEmpty()) return std::nullopt;
  return value.toStdString();
}

/// jsinspector-modern keeps one inspector per process, and every packager
/// connection hears about every page that is removed, on the remover's thread
/// (InspectorImpl::removePage calls each IPageStatusListener under its lock).
/// Two inspectors would have two inspector threads reach each other's
/// connection, so only one may exist at a time.
std::atomic<bool> inspectorExists{false};

void validate(const QnxInspector::Options& options) {
  const QString scheme = options.server.scheme();
  if (!options.server.isValid() || options.server.host().isEmpty() ||
      (scheme != QLatin1String("http") && scheme != QLatin1String("https"))) {
    throw std::invalid_argument("QnxInspector needs the http(s) URL of the Metro server");
  }
  if (options.appId.isEmpty()) {
    throw std::invalid_argument("QnxInspector needs an application id");
  }
}

}  // namespace

QString QnxInspector::deviceIdFor(const QString& appId) {
  // RCTInspectorDevServerHelper.mm getInspectorDeviceId hashes
  // "apple-<identifierForVendor>-<bundleId>-fusebox", DevServerHelper.kt
  // inspectorDeviceId "android-<packageName>-<ANDROID_ID>-fusebox". Stable
  // across launches and reloads. machineUniqueId may be empty (no machine-id);
  // the id is then stable per app but not unique across machines.
  const QByteArray raw = QByteArrayLiteral("qnx-") + appId.toUtf8() + '-' +
      QSysInfo::machineUniqueId() + QByteArrayLiteral("-fusebox");
  return QString::fromLatin1(QCryptographicHash::hash(raw, QCryptographicHash::Sha256).toHex());
}

QUrl QnxInspector::deviceUrlFor(const QUrl& server, const QString& deviceName,
                                const QString& appId, const QString& deviceId) {
  QUrl url = server;
  url.setPath(QStringLiteral("/inspector/device"));
  QUrlQuery query;
  query.addQueryItem(QStringLiteral("name"), deviceName);
  query.addQueryItem(QStringLiteral("app"), appId);
  query.addQueryItem(QStringLiteral("device"), deviceId);
  // InspectorFlags::getIsProfilingBuild() is false unless React Native is
  // built with REACT_NATIVE_DEBUGGER_MODE_PROD, which this platform never sets.
  query.addQueryItem(QStringLiteral("profiling"), QStringLiteral("false"));
  url.setQuery(query);
  return url;
}

QnxInspector::Impl::Impl(QnxInspector::Options options)
    : options_(std::move(options)),
      deviceName_(orDefault(options_.deviceName, QSysInfo::machineHostName())),
      deviceId_(QnxInspector::deviceIdFor(options_.appId)),
      deviceUrl_(QnxInspector::deviceUrlFor(options_.server, deviceName_, options_.appId, deviceId_)),
      gui_(std::make_unique<QueuedCallTarget>()) {
  metadata_.appDisplayName = stdString(orDefault(options_.appName, options_.appId));
  metadata_.appIdentifier = stdString(options_.appId);
  metadata_.deviceName = stdString(deviceName_);
  metadata_.integrationName = kIntegrationName;
  metadata_.platform = stdString(options_.platform);
#ifdef RNQNX_REACT_NATIVE_VERSION
  metadata_.reactNativeVersion = RNQNX_REACT_NATIVE_VERSION;
#endif
  // start() cleans up after itself on the inspector thread when it throws;
  // thread_ is then joined by its own destructor.
  thread_.call([this] { start(); });
}

void QnxInspector::Impl::start() {
  try {
    // HostTarget runs its own work on this thread: inline when already here,
    // the way RCTHost's main-queue executor does. HostTarget::create
    // guarantees the executor is not called once the target is gone, and the
    // copies it keeps hold only a shared_ptr to the queue, which any thread
    // may release.
    hostTarget_ = jsinspector::HostTarget::create(
        *this, [queue = thread_.queue()](std::function<void()>&& callback) {
          queue->runOrPost(std::move(callback));
        });
    pageId_ = jsinspector::getInspectorInstance().addPage(
        kPageDescription,
        /* vm */ "",
        [weakTarget = std::weak_ptr<jsinspector::HostTarget>(hostTarget_)](
            std::unique_ptr<jsinspector::IRemoteConnection> remote)
            -> std::unique_ptr<jsinspector::ILocalConnection> {
          // Called on this thread by InspectorPackagerConnection's
          // handleConnect. A page that is going away refuses the session;
          // the proxy is then told it disconnected.
          if (const auto target = weakTarget.lock()) {
            return target->connect(std::move(remote));
          }
          return nullptr;
        },
        // nativePageReloads: Page.reload reaches onReload. Metro's
        // /open-debugger ignores pages without it (dev-middleware
        // openDebuggerMiddleware.js). nativeSourceCodeFetching stays false:
        // loadNetworkResource is not implemented, so the proxy fetches
        // sources and source maps from Metro itself.
        jsinspector::InspectorTargetCapabilities{.nativePageReloads = true,
                                         .nativeSourceCodeFetching = false});
    packager_ = std::make_unique<jsinspector::InspectorPackagerConnection>(
        deviceUrl_.toString(QUrl::FullyEncoded).toStdString(),
        deviceName_.toStdString(),
        options_.appId.toStdString(),
        std::make_unique<inspector::QtInspectorPackagerDelegate>(thread_.queue(),
                                                                 thread_.context()));
    packager_->connect();
  } catch (...) {
    stop();
    throw;
  }
}

void QnxInspector::Impl::stop() noexcept {
  // removePage disconnects every session of this page (the packager
  // connection is an IPageStatusListener), so no HostTargetSession outlives
  // the target: HostTarget::connect requires connections to be destroyed
  // before the target, on its thread.
  if (pageId_ >= 0) {
    jsinspector::getInspectorInstance().removePage(pageId_);
    pageId_ = -1;
  }
  if (packager_) {
    packager_->closeQuietly();
    packager_.reset();
  }
  hostTarget_.reset();
}

QnxInspector::Impl::~Impl() {
  thread_.call([this] {
    if (reserved_) {
      std::fprintf(stderr,
                   "RNQNX_FATAL QnxInspector destroyed while a QnxInspectorRuntime is "
                   "registered; destroy the runtime registration first\n");
      std::terminate();
    }
    stop();
  });
  // thread_ is destroyed next: it closes the queue, so a late post from the
  // JavaScript thread is dropped, and joins. gui_ goes after it.
}

jsinspector::HostTargetMetadata QnxInspector::Impl::getMetadata() {
  return metadata_;
}

void QnxInspector::Impl::onReload(const PageReloadRequest& /*request*/) {
  if (!options_.onReload) return;
  gui_->postCall([callback = options_.onReload]() { callback(); });
}

void QnxInspector::Impl::onSetPausedInDebuggerMessage(
    const OverlaySetPausedInDebuggerMessageRequest& request) {
  if (!options_.onPausedMessage) return;
  std::optional<QString> message;
  if (request.message) message = QString::fromStdString(*request.message);
  gui_->postCall([callback = options_.onPausedMessage, message = std::move(message)]() {
    callback(message);
  });
}

void QnxInspector::Impl::reserve() {
  thread_.call([this] {
    if (reserved_) {
      throw std::logic_error(
          "QnxInspector already has a registered runtime; destroy the previous "
          "QnxInspectorRuntime first");
    }
    reserved_ = true;
  });
}

void QnxInspector::Impl::releaseReservation() {
  thread_.call([this] { reserved_ = false; });
}

QnxInspector::Impl::Targets QnxInspector::Impl::registerRuntime(
    jsinspector::InstanceTargetDelegate& instanceDelegate,
    jsinspector::RuntimeTargetDelegate& runtimeDelegate,
    facebook::react::RuntimeExecutor executor) {
  Targets targets;
  thread_.call([&] {
    if (!reserved_ || !hostTarget_ || targets.instance != nullptr) {
      throw std::logic_error("QnxInspector::Impl::registerRuntime without a reservation");
    }
    auto& instance = hostTarget_->registerInstance(instanceDelegate);
    try {
      targets.runtime = &instance.registerRuntime(runtimeDelegate, std::move(executor));
    } catch (...) {
      hostTarget_->unregisterInstance(instance);
      throw;
    }
    targets.instance = &instance;
  });
  return targets;
}

void QnxInspector::Impl::unregisterRuntime(const Targets& targets) {
  thread_.call([&] {
    // RuntimeAgents are destroyed here, on the session thread, so Hermes's
    // CDPAgents queue their disposal (CDPAgent.h: "can be done on an
    // arbitrary thread"); the frontend gets Runtime.executionContextDestroyed.
    targets.instance->unregisterRuntime(*targets.runtime);
    hostTarget_->unregisterInstance(*targets.instance);
    reserved_ = false;
  });
}

QnxInspector::QnxInspector(Options options) {
  validate(options);
  if (inspectorExists.exchange(true)) {
    throw std::logic_error("Only one QnxInspector may exist at a time");
  }
  try {
    impl_ = std::make_unique<Impl>(std::move(options));
  } catch (...) {
    inspectorExists = false;
    throw;
  }
}

QnxInspector::~QnxInspector() {
  impl_.reset();
  inspectorExists = false;
}

int QnxInspector::pageId() const noexcept {
  return impl_->pageId();
}

QString QnxInspector::deviceId() const {
  return impl_->deviceId();
}

QUrl QnxInspector::deviceUrl() const {
  return impl_->deviceUrl();
}

}  // namespace rnqnx::runtime
