#pragma once

#include <QJsonObject>
#include <QString>

#include <cstdint>
#include <memory>
#include <variant>

QT_BEGIN_NAMESPACE
class QQmlEngine;
class QQuickItem;
QT_END_NAMESPACE

namespace rnqnx::embed {

/// What to mount: one registered React Native component from one bundle.
/// Passed to {@link ReactRoot::mount}.
struct MountOptions {
  /// Path of the bundle file: Hermes bytecode (`.hbc`) or JavaScript source.
  /// JavaScript source needs a Hermes build that can compile, which the lean
  /// QNX runtime is not; ship bytecode there.
  QString bundlePath;
  /// The name the bundle passed to `AppRegistry.registerComponent`.
  QString componentName;
  /// Props for the root component. Empty means `{}`.
  QJsonObject initialProps;
};

/// Why {@link ReactRoot::mount} refused or failed. The values are stable and
/// are also the numeric codes of the C entry point (`rnqnx_embed.h`).
enum class MountErrorCode {
  /// An empty bundle path or component name, or a call off the GUI thread.
  InvalidArgument = 1,
  /// The Qt this process runs differs in major or minor version from the Qt
  /// the library was built against.
  QtVersionMismatch = 2,
  /// The bundle file could not be opened or read.
  BundleUnreadable = 3,
  /// The bundle threw while it was evaluated, or reported a fatal error.
  BundleFailed = 4,
  /// Starting the surface failed: the component is not registered, it threw
  /// on first render, or a view could not be mounted.
  SurfaceFailed = 5,
};

/// A failed {@link ReactRoot::mount}: a stable code and a readable message.
struct MountError {
  MountErrorCode code;
  QString message;
};

class ReactRoot;

/// The result of {@link ReactRoot::mount}: a mounted root, or the reason
/// there is none.
using MountResult = std::variant<std::unique_ptr<ReactRoot>, MountError>;

/// A React Native app mounted inside a Qt Quick item that another application
/// owns, such as a shell that draws its own scene in its own `QQuickWindow`.
///
/// The root is a child item that fills `parent` and follows its size; React
/// lays the app out at that size and reports it through `Dimensions`. Nothing
/// is drawn outside the parent's rectangle, and touches outside it, or on
/// items of the host scene drawn above it, do not reach JavaScript. Keyboard
/// focus and modals stay inside the root.
///
/// Destroying the object unmounts the app, stops its surface and releases its
/// Hermes runtime. GUI thread only, like every Qt Quick item.
///
/// @example
/// ```cpp
/// auto result = rnqnx::embed::ReactRoot::mount(*slot, *qmlEngine(slot),
///     {QStringLiteral("/marathon/store/apps/photos/main.hbc"), QStringLiteral("Photos"), {}});
/// if (auto* error = std::get_if<rnqnx::embed::MountError>(&result)) {
///   qWarning() << "photos did not start:" << error->message;
///   return;
/// }
/// photos_ = std::move(std::get<std::unique_ptr<rnqnx::embed::ReactRoot>>(result));
/// // Later: photos_.reset() unmounts it.
/// ```
class ReactRoot final {
 public:
  /// Mounts `options.componentName` from `options.bundlePath` into `parent`
  /// and returns once the bundle has run and the first render has been
  /// committed. JavaScript runs on the calling thread, which blocks until
  /// then.
  ///
  /// `engine` compiles the Qt Quick types React's views are drawn with; pass
  /// the engine that owns the scene. `engine` must outlive the returned root.
  /// `parent` should too: if it goes first the app stops drawing, and the
  /// root must still be destroyed.
  static MountResult mount(QQuickItem& parent, QQmlEngine& engine, const MountOptions& options);

  /// Unmounts the app and releases its runtime.
  ~ReactRoot();

  ReactRoot(const ReactRoot&) = delete;
  ReactRoot& operator=(const ReactRoot&) = delete;
  ReactRoot(ReactRoot&&) = delete;
  ReactRoot& operator=(ReactRoot&&) = delete;

  /// Sends the hardware Back press to the app, as Android's back button does:
  /// `BackHandler` listeners run newest first and the first to return true
  /// handles it (React Navigation and Expo Router pop a screen that way).
  /// Returns true when one did. False means the app is at its root, or its
  /// bundle has no Marathon `BackHandler`; the host then closes the app.
  /// Call it from an idle event handler, not from inside a mount.
  bool hardwareBack();

  /// Sends a hardware control (an `RNQNX_INPUT_*` kind of rnqnx_embed_host.h
  /// and its value) to the app's `marathon.MediaInput` listeners. Returns true
  /// when a listener for that control exists and was called; false means the
  /// app has none and the host should do its own default. Call it from an
  /// idle event handler, like {@link hardwareBack}.
  bool hardwareInput(std::uint32_t kind, std::int32_t value);

  /// The item React draws into: a child of the `parent` given to
  /// {@link mount} that fills it.
  QQuickItem& item() const noexcept;

 private:
  struct Impl;
  explicit ReactRoot(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace rnqnx::embed
