// SPDX-License-Identifier: MIT
#pragma once

#include "PixelWorker.h"

#include <QObject>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>

namespace rnqnx::embedhost {

/// What one mounted app shares between its Nitro objects: who listens for the
/// host's events and hardware controls, the worker its pixel jobs run on, and
/// what must be handed back to the host when the app is unmounted.
///
/// A Nitro constructor is not told which app is constructing it, so objects
/// take the services of the app whose JavaScript is running (`current()`) and
/// pass them on to the objects they create. GUI thread only, except where a
/// member says otherwise.
class RootHostServices final : public std::enable_shared_from_this<RootHostServices> {
 public:
  /// A host event (rnqnx_embed_host_event) offered to one listener.
  using EventSink = std::function<void(std::uint32_t kind, std::int64_t a, std::int64_t b)>;
  /// A hardware control (rnqnx_embed_input) offered to one listener. True when
  /// the listener is for that control and was called.
  using InputSink = std::function<bool(std::uint32_t kind, std::int32_t value)>;

  /// `isRunningJavaScript` says whether the app's JavaScript is running on
  /// the calling thread.
  static std::shared_ptr<RootHostServices> create(std::function<bool()> isRunningJavaScript);
  ~RootHostServices();
  RootHostServices(const RootHostServices&) = delete;
  RootHostServices& operator=(const RootHostServices&) = delete;

  /// The services of the app whose JavaScript is calling. Throws
  /// `embed/no-app` when no mounted app is running JavaScript, which a call
  /// from JavaScript cannot reach.
  static std::shared_ptr<RootHostServices> current();
  /// Offers a host event to every mounted app.
  static void deliverToAll(std::uint32_t kind, std::int64_t a, std::int64_t b);

  /// Adds a listener and returns the id that removes it.
  std::uint64_t addEventSink(EventSink sink);
  std::uint64_t addInputSink(InputSink sink);
  /// Registers what to hand back to the host if the app is unmounted first
  /// (an open camera). Returns the id that removes it.
  std::uint64_t addCloseAction(std::function<void()> action);
  /// Removes a listener or close action. Unknown ids are ignored, so a
  /// subscription's `remove` can be called twice.
  void remove(std::uint64_t id);
  /// A number no other pending capture of this process uses.
  static std::uint64_t nextCaptureToken();

  void deliver(std::uint32_t kind, std::int64_t a, std::int64_t b);
  /// True when at least one listener took the control.
  bool deliverInput(std::uint32_t kind, std::int32_t value);

  /// Runs `job` on the app's worker thread.
  void runOnWorker(std::function<void()> job);
  /// Runs `work` on the GUI thread later; dropped once the app is unmounted.
  /// Callable from the worker thread.
  void runOnGui(std::function<void()> work);

  /// Unmount: stops the worker, runs the close actions and forgets every
  /// listener. Called while the app's runtime is still alive.
  void close();

 private:
  explicit RootHostServices(std::function<bool()> isRunningJavaScript);

  std::function<bool()> isRunningJavaScript_;
  std::uint64_t nextId_{1};
  std::map<std::uint64_t, EventSink> eventSinks_;
  std::map<std::uint64_t, InputSink> inputSinks_;
  std::map<std::uint64_t, std::function<void()>> closeActions_;
  PixelWorker worker_;
  /// Receiver of runOnGui(); deleting it drops what is still queued.
  std::unique_ptr<QObject> guiReceiver_{std::make_unique<QObject>()};
  bool closed_{false};
};

}  // namespace rnqnx::embedhost
