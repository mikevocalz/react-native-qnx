// SPDX-License-Identifier: MIT
#pragma once

#include <QString>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

namespace rnqnx::runtime {

class QtReactHost;

/// React Native DevTools for one app window, over the Chrome DevTools Protocol
/// (CDP), built on React Native 0.88's jsinspector-modern. Only built with
/// RNQNX_ENABLE_INSPECTOR, which needs the development client and a build in
/// which React Native compiles its debugger (CMAKE_BUILD_TYPE=Debug or
/// REACT_NATIVE_DEBUG_OPTIMIZED). See docs/getting-started/devtools.md.
///
/// Shape. This object is React Native's HostTarget
/// (ReactCommon/jsinspector-modern/HostTarget.h): one debuggable page that
/// lives across reloads, as RCTHost does on iOS and ReactHostImpl on Android.
/// It adds the page to jsinspector-modern's process-wide inspector
/// (InspectorInterfaces.h, getInspectorInstance().addPage) and keeps an
/// InspectorPackagerConnection (InspectorPackagerConnection.h) to Metro's
/// `/inspector/device` endpoint, so React Native DevTools (`j` in Metro or the
/// Expo CLI) can open it. Each React host registers its runtime through a
/// `QnxInspectorRuntime` for as long as it lives, the way ReactInstance
/// registers an InstanceTarget and a RuntimeTarget (ReactInstance.cpp).
///
/// Off unless asked. Constructing this object is the opt-in: nothing is
/// registered and no socket is opened before it exists.
///
/// Threads. Construct and destroy on the GUI thread. The Metro socket, the
/// reconnect timers and every jsinspector-modern target call run on a thread
/// this object owns, never on the GUI or JavaScript thread, so the debugger
/// keeps receiving messages while Hermes is paused at a breakpoint in either
/// host mode. `onReload` and `onPausedMessage` run on the GUI thread.
///
/// Lifetime. Only one may exist at a time (jsinspector-modern's inspector is a
/// process-wide singleton). Must outlive every `QnxInspectorRuntime` made from
/// it; destroying it with one still registered terminates the process.
class QnxInspector final {
 public:
  struct Options {
    /// http(s)://host:port of the Metro server, as the development client
    /// fetches the bundle from it.
    QUrl server;
    /// Reverse-DNS application id. Part of the device id and Metro's `app=`.
    QString appId;
    /// Shown in React Native DevTools' title. Defaults to `appId`.
    QString appName;
    /// Shown after the app name. Defaults to this machine's host name.
    QString deviceName;
    /// JavaScript platform reported in the host metadata.
    QString platform{QStringLiteral("qnx")};
    /// Page.reload from DevTools. GUI thread.
    std::function<void()> onReload;
    /// Overlay.setPausedInDebuggerMessage: a message while paused, nullopt to
    /// clear it. GUI thread. With JavaScript on the GUI thread (the default
    /// host mode) the GUI thread is the paused thread, so the message is only
    /// delivered once execution resumes, followed at once by the clear.
    std::function<void(const std::optional<QString>& message)> onPausedMessage;
  };

  /// The device id this app reports to Metro: stable for one app on one
  /// machine, like the iOS and Android ids (a SHA-256 of a platform tag, the
  /// app id, QSysInfo::machineUniqueId and "fusebox", the recipe of
  /// RCTInspectorDevServerHelper.mm getInspectorDeviceId and
  /// DevServerHelper.kt inspectorDeviceId). `POST /open-debugger?device=<id>`
  /// opens DevTools for it.
  static QString deviceIdFor(const QString& appId);
  /// `<server>/inspector/device?name=&app=&device=&profiling=false`, the URL
  /// RCTInspectorDevServerHelper.mm and DevServerHelper.kt build.
  static QUrl deviceUrlFor(const QUrl& server, const QString& deviceName,
                           const QString& appId, const QString& deviceId);

  /// Registers the page and starts connecting to Metro. A Metro that is not
  /// running is retried with React Native's own back-off (2 s doubling to
  /// 120 s, InspectorPackagerConnection.cpp). Throws std::logic_error when
  /// another QnxInspector exists, and std::invalid_argument when `server` is
  /// not an http(s) URL or `appId` is empty.
  explicit QnxInspector(Options options);
  /// Removes the page (Metro and open DevTools see it go) and closes the
  /// connection, then stops the inspector thread.
  ~QnxInspector();

  QnxInspector(const QnxInspector&) = delete;
  QnxInspector& operator=(const QnxInspector&) = delete;
  QnxInspector(QnxInspector&&) = delete;
  QnxInspector& operator=(QnxInspector&&) = delete;

  /// jsinspector-modern's id for this page.
  int pageId() const noexcept;
  QString deviceId() const;
  QUrl deviceUrl() const;

 private:
  friend class QnxInspectorRuntime;
  class Impl;
  std::unique_ptr<Impl> impl_;
};

/// One React host's Hermes runtime, registered with a QnxInspector: React
/// Native's InstanceTarget and RuntimeTarget (InstanceTarget.h,
/// RuntimeTarget.h), with HermesRuntimeTargetDelegate
/// (ReactCommon/hermes/inspector-modern/chrome/HermesRuntimeTargetDelegate.h)
/// supplying the Debugger, Runtime, Profiler and HeapProfiler domains.
///
/// Create it on the GUI thread right after the host and before the bundle is
/// evaluated: the constructor returns once the inspector's console and
/// debugger hooks are installed in the runtime, so DevTools sees every log
/// and every script, as ReactInstance guarantees by buffering JavaScript until
/// its inspector setup is done. A QnxInspector takes one registration at a
/// time (HostTarget holds one instance); a second throws std::logic_error.
///
/// Teardown. The registration ends at whichever comes first: this object's
/// destruction, or the host's own teardown (a QtReactHost teardown hook, run
/// while Hermes is alive). Either way the targets are unregistered on the
/// inspector thread and the Hermes delegate is released on the JavaScript
/// thread, the order ReactInstance::unregisterFromInspector and HermesJSRuntime
/// use; no inspector work reaches the runtime after the host is gone. The
/// QnxInspector must outlive this object.
///
/// CDP work for the runtime goes through the host's task queue, so it runs on
/// the thread that owns the runtime in both host modes and is dropped once the
/// host closes that queue. While the runtime is paused, Hermes runs it through
/// the debugger's interrupt instead (RuntimeTaskRunner.h).
class QnxInspectorRuntime final {
 public:
  QnxInspectorRuntime(QnxInspector& inspector, QtReactHost& host);
  ~QnxInspectorRuntime();

  QnxInspectorRuntime(const QnxInspectorRuntime&) = delete;
  QnxInspectorRuntime& operator=(const QnxInspectorRuntime&) = delete;
  QnxInspectorRuntime(QnxInspectorRuntime&&) = delete;
  QnxInspectorRuntime& operator=(QnxInspectorRuntime&&) = delete;

 private:
  class State;
  std::shared_ptr<State> state_;
  QtReactHost* host_;
};

}  // namespace rnqnx::runtime
