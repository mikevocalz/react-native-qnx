#include "react-native-qnx/embed/ReactRoot.h"

#include "EmbeddedRootItem.h"
#include "JsonToDynamic.h"
#include "host/NitroInstall.h"
#include "host/camera/CameraPreviewView.h"
#include "react-native-qnx/embed/CoreViewTypes.h"
#include "react-native-qnx/embed/SurfaceRoot.h"
#include "react-native-qnx/runtime/QtMappedFileBuffer.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QnxImageProvider.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QCoreApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QThread>
#include <QtGlobal>

#include <cstdint>
#include <exception>
#include <memory>
#include <optional>

namespace rnqnx::embed {
namespace {

constexpr facebook::react::SurfaceId kSurfaceId = 1;
// The image:// authority this library serves data: URIs and the decoded cache
// under, distinct from the "rnqnx" a host's own copy would register.
constexpr const char* kImageProviderId = "rnqnx-embed";

MountError failure(MountErrorCode code, QString message) {
  return MountError{code, std::move(message)};
}

/// The first failure the host has recorded since `firstReport`, or empty.
QString hostFailure(runtime::QtReactHost& host, std::size_t firstReport) {
  if (!host.lastError().isEmpty()) return host.lastError();
  const auto& reports = host.javaScriptErrors();
  for (auto i = firstReport; i < reports.size(); ++i) {
    if (reports[i].isFatal) {
      return reports[i].message.empty() ? QStringLiteral("JavaScript reported a fatal error")
                                        : QString::fromStdString(reports[i].message);
    }
  }
  for (const auto& mount : host.delegate().lastFailures()) {
    return QStringLiteral("view %1 could not be mounted: %2").arg(mount.tag).arg(mount.detail);
  }
  return {};
}

/// Refuses a Qt whose major or minor version differs from the one this
/// library was built against. The library is qualified against one Qt minor
/// release; a system image with another is refused rather than run untested.
std::optional<MountError> checkQtVersion() {
  const QByteArray runtime(qVersion());
  const QList<QByteArray> parts = runtime.split('.');
  bool majorOk = false;
  bool minorOk = false;
  const int major = parts.size() > 0 ? parts[0].toInt(&majorOk) : -1;
  const int minor = parts.size() > 1 ? parts[1].toInt(&minorOk) : -1;
  if (majorOk && minorOk && major == QT_VERSION_MAJOR && minor == QT_VERSION_MINOR) {
    return std::nullopt;
  }
  return failure(MountErrorCode::QtVersionMismatch,
                 QStringLiteral("built against Qt %1.%2, running on Qt %3")
                     .arg(QT_VERSION_MAJOR)
                     .arg(QT_VERSION_MINOR)
                     .arg(QString::fromLatin1(runtime)));
}

}  // namespace

struct ReactRoot::Impl {
  // Declaration order is the reverse of destruction order: the follower goes
  // first, then the host (stopping the surface and releasing Hermes), then the
  // surface wiring that the host mounted into, the QML types, and the item.
  std::unique_ptr<QQuickItem> root;
  std::unique_ptr<views::QtQuickItemFactory> factory;
  std::unique_ptr<SurfaceRoot> surface;
  /// Shared by the app's Nitro objects; the host closes it as it tears down.
  std::shared_ptr<embedhost::RootHostServices> hostServices;
  std::unique_ptr<runtime::QtReactHost> host;
  std::unique_ptr<SurfaceSizeFollower> follower;
  QMetaObject::Connection parentWidth;
  QMetaObject::Connection parentHeight;
  QMetaObject::Connection windowChanged;

  ~Impl() {
    QObject::disconnect(parentWidth);
    QObject::disconnect(parentHeight);
    QObject::disconnect(windowChanged);
    follower.reset();
    if (host) {
      // Unmount while the runtime can still run React's cleanup, then let the
      // removals it commits reach the item tree before Hermes goes. A throw
      // from an unmount effect must not reach this destructor's noexcept and
      // terminate the shell that hosts the root; the host is released anyway.
      try {
        host->stopSurface(kSurfaceId);
        settle(*host);
      } catch (const std::exception& exception) {
        qWarning("rnqnx embed: unmount failed: %s", exception.what());
      } catch (...) {
        qWarning("rnqnx embed: unmount failed");
      }
    }
  }

  static void settle(runtime::QtReactHost& host) {
    for (int i = 0; i < kSettlePasses; ++i) {
      host.drainMicrotasks();
      host.pumpEvents();
    }
  }

  /// Passes of microtasks and posted events that let one render commit and
  /// mount; the standalone runner uses the same count before a screenshot.
  static constexpr int kSettlePasses = 20;
};

ReactRoot::ReactRoot(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

ReactRoot::~ReactRoot() = default;

QQuickItem& ReactRoot::item() const noexcept {
  return *impl_->root;
}

bool ReactRoot::hardwareBack() {
  runtime::QtReactHost& host = *impl_->host;
  static constexpr const char* kPress =
      "globalThis.__rnqnxBackHandled = typeof globalThis.__rnqnxHardwareBack === 'function' && "
      "globalThis.__rnqnxHardwareBack() === true;";
  if (!host.evaluate(kPress, "rnqnx-embed-back.js")) {
    qWarning("rnqnx embed: back press failed: %s", qUtf8Printable(host.lastError()));
    return false;
  }
  // evaluate() ran the listeners before it returned, so the answer is set.
  // Reading it also clears it: an answer is never read twice, and a press
  // whose script did not run reads false rather than an earlier press's true.
  bool handled = false;
  host.runOnJsThread([&host, &handled] {
    auto& runtime = host.runtime();
    auto global = runtime.global();
    const auto value = global.getProperty(runtime, "__rnqnxBackHandled");
    handled = value.isBool() && value.getBool();
    global.setProperty(runtime, "__rnqnxBackHandled", facebook::jsi::Value::undefined());
  });
  // The pop a listener started commits and mounts before the caller looks.
  Impl::settle(host);
  return handled;
}

bool ReactRoot::hardwareInput(std::uint32_t kind, std::int32_t value) {
  const bool handled = impl_->hostServices->deliverInput(kind, value);
  // What a listener changed commits and mounts before the caller looks.
  if (handled) Impl::settle(*impl_->host);
  return handled;
}

MountResult ReactRoot::mount(QQuickItem& parent, QQmlEngine& engine, const MountOptions& options) {
  if (QCoreApplication::instance() == nullptr ||
      QThread::currentThread() != QCoreApplication::instance()->thread()) {
    return failure(MountErrorCode::InvalidArgument,
                   QStringLiteral("mount must run on the GUI thread of a running QGuiApplication"));
  }
  if (options.bundlePath.isEmpty()) {
    return failure(MountErrorCode::InvalidArgument, QStringLiteral("bundlePath is empty"));
  }
  if (options.componentName.isEmpty()) {
    return failure(MountErrorCode::InvalidArgument, QStringLiteral("componentName is empty"));
  }
  if (auto mismatch = checkQtVersion()) return *mismatch;

  QString readError;
  auto bundle = runtime::QtMappedFileBuffer::open(options.bundlePath, &readError);
  if (!bundle) {
    return failure(MountErrorCode::BundleUnreadable,
                   QStringLiteral("cannot read %1: %2").arg(options.bundlePath, readError));
  }

  auto impl = std::make_unique<Impl>();
  impl->root = makeRootItem();
  QQuickItem* root = impl->root.get();
  root->setParentItem(&parent);
  root->setSize(parent.size());
  impl->parentWidth = QObject::connect(&parent, &QQuickItem::widthChanged, root,
                                       [root, &parent] { root->setWidth(parent.width()); });
  impl->parentHeight = QObject::connect(&parent, &QQuickItem::heightChanged, root,
                                        [root, &parent] { root->setHeight(parent.height()); });

  // This library's own image provider id, set before the factory registers
  // the provider (QnxImageProvider.h). Only this library's copy changes.
  views::QnxImageProvider::setProviderId(kImageProviderId);
  impl->factory = std::make_unique<views::QtQuickItemFactory>(engine);
  registerCoreViewTypes(*impl->factory);
  embedhost::registerCameraPreviewComponent();
  embedhost::registerCameraPreviewView(*impl->factory);
  impl->surface = std::make_unique<SurfaceRoot>(*impl->factory, *root, kSurfaceId);
  embedhost::mapCameraPreviewView(impl->surface->adapter());
  impl->surface->touchDispatcher().setRequiresTopmostRoot(true);
  impl->host = std::make_unique<runtime::QtReactHost>(impl->surface->adapter());
  runtime::QtReactHost& host = *impl->host;
  host.delegate().setTouchDispatcher(&impl->surface->touchDispatcher());
  impl->windowChanged = QObject::connect(root, &QQuickItem::windowChanged, root,
                                         [&host](QQuickWindow* window) { host.attachFrameWindow(window); });

  const auto firstReport = host.javaScriptErrors().size();
  host.installTurboModuleBinding();
  host.installComponentProvider();
  host.installPlatformConstants();
  host.installTimers();
  impl->hostServices = embedhost::installHostNitro(host);
  const bool evaluated = host.evaluate(bundle, options.bundlePath.toStdString());
  if (const auto error = hostFailure(host, firstReport); !evaluated || !error.isEmpty()) {
    return failure(MountErrorCode::BundleFailed,
                   error.isEmpty() ? QStringLiteral("the bundle threw while loading") : error);
  }

  impl->follower = std::make_unique<SurfaceSizeFollower>(*impl->surface, host);
  const QSizeF size = impl->surface->size();
  host.startSurface(kSurfaceId, options.componentName.toStdString(),
                    static_cast<float>(size.width()), static_cast<float>(size.height()),
                    jsonObjectToDynamic(options.initialProps));
  host.setWindowSize(static_cast<float>(size.width()), static_cast<float>(size.height()),
                     impl->surface->devicePixelRatio());
  Impl::settle(host);
  if (const auto error = hostFailure(host, firstReport); !error.isEmpty()) {
    return failure(MountErrorCode::SurfaceFailed, error);
  }
  return std::unique_ptr<ReactRoot>(new ReactRoot(std::move(impl)));
}

}  // namespace rnqnx::embed
