// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/QnxInspector.h"

#include "QnxInspectorImpl.h"

#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/runtime/QtRuntimeTaskQueue.h"

#include <hermes/hermes.h>
#include <hermes/inspector-modern/chrome/HermesRuntimeTargetDelegate.h>

#include <QDebug>

#include <atomic>
#include <cstdio>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <utility>
#include <vector>

namespace rnqnx::runtime {
namespace {

namespace jsinspector = facebook::react::jsinspector_modern;
using RuntimeCallback = std::function<void(facebook::jsi::Runtime&)>;

/// The host's runtime as the HermesRuntime that HermesRuntimeTargetDelegate
/// needs. QtReactHost creates it with facebook::hermes::makeHermesRuntime
/// (QtReactHost.cpp); this checks rather than assumes it. IHermes is reached
/// through JSI's castInterface (jsi.h), which HermesRuntimeImpl answers with
/// itself (hermes.cpp, HermesRuntimeImpl::castInterface); IHermes is a base of
/// HermesRuntime (hermes.h). A runtime wrapped by a JSI decorator forwards
/// castInterface to the runtime inside, whose address then differs from the
/// one the host hands out: that is refused, because the debugger must attach
/// to the runtime that actually runs the app's JavaScript.
facebook::hermes::HermesRuntime& hermesRuntimeOf(facebook::jsi::Runtime& runtime) {
  auto* hermesApi = facebook::jsi::castInterface<facebook::hermes::IHermes>(&runtime);
  if (hermesApi == nullptr) {
    throw std::runtime_error("React Native DevTools needs a Hermes runtime");
  }
  auto* hermes = static_cast<facebook::hermes::HermesRuntime*>(hermesApi);
  if (static_cast<facebook::jsi::Runtime*>(hermes) != &runtime) {
    throw std::runtime_error(
        "React Native DevTools needs the Hermes runtime itself, not a wrapper around it");
  }
  return *hermes;
}

[[noreturn]] void fatal(const char* what) noexcept {
  std::fprintf(stderr, "RNQNX_FATAL QnxInspectorRuntime teardown failed: %s\n", what);
  std::terminate();
}

/// The RuntimeExecutor the RuntimeTarget gets, from any thread.
///
/// Until `flush`, callbacks are held: RuntimeTarget::create installs the
/// console handler, the debugger session observer and the other globals
/// through this executor (RuntimeTarget::installGlobals), and those must be in
/// place before the bundle runs. ReactInstance gets the same guarantee by
/// buffering JavaScript until its inspector setup is done
/// (BufferedRuntimeExecutor in ReactInstance.cpp); here the setup is done
/// before the bundle is evaluated, so the inspector's own callbacks are the
/// ones held, and `flush` runs them on the JavaScript thread before the
/// constructor returns.
///
/// After `flush` every callback is posted to the host's task queue, which runs
/// it as a RuntimeScheduler task on the runtime's owner thread in both host
/// modes; ReactInstance gives RuntimeTarget an executor that goes through the
/// RuntimeScheduler too. The queue is closed while Hermes is still alive and
/// drains what it accepted, so `runtime` is valid whenever a posted callback
/// runs; work offered after the close is dropped, which is all a closing host
/// can do with it.
class SetupRuntimeExecutor final {
 public:
  SetupRuntimeExecutor(std::weak_ptr<QtRuntimeTaskQueue> queue, facebook::jsi::Runtime& runtime)
      : queue_(std::move(queue)), runtime_(&runtime) {}

  void execute(RuntimeCallback&& callback) {
    {
      std::lock_guard lock(mutex_);
      if (holding_) {
        held_.push_back(std::move(callback));
        return;
      }
    }
    const auto owner = queue_.lock();
    if (!owner) return;
    try {
      owner->post([runtime = runtime_, callback = std::move(callback)]() { callback(*runtime); });
    } catch (const std::exception&) {
      // QtRuntimeTaskQueue::post throws once the host has closed the queue.
    }
  }

  /// JavaScript thread, with exclusive use of the runtime: runs what was held,
  /// in order, then posts from now on. A callback that arrives meanwhile is
  /// posted and runs after these, on this same thread.
  void flush() {
    std::vector<RuntimeCallback> held;
    {
      std::lock_guard lock(mutex_);
      held.swap(held_);
      holding_ = false;
    }
    for (auto& callback : held) {
      try {
        callback(*runtime_);
      } catch (const std::exception& error) {
        qWarning() << "Inspector setup in the runtime failed:" << error.what();
      }
    }
  }

 private:
  std::mutex mutex_;
  bool holding_{true};
  std::vector<RuntimeCallback> held_;
  const std::weak_ptr<QtRuntimeTaskQueue> queue_;
  facebook::jsi::Runtime* const runtime_;
};

}  // namespace

/// Shared by the QnxInspectorRuntime and the host teardown hook, so whichever
/// of the two ends the registration first does it, and only once.
class QnxInspectorRuntime::State final {
 public:
  explicit State(QnxInspector::Impl& inspector) : inspector_(inspector) {}

  /// GUI thread, host alive. Throws on failure; nothing is left registered.
  void attach(QtReactHost& host) {
    inspector_.reserve();
    try {
      attachReserved(host);
    } catch (...) {
      inspector_.releaseReservation();
      throw;
    }
  }

  /// From the QnxInspectorRuntime destructor (GUI thread, host alive).
  void detachFromGui(QtReactHost* host) noexcept {
    // Checked before the host is touched: after the host's teardown hook has
    // run, the host may be gone.
    if (detached_.exchange(true)) return;
    try {
      // Inspector thread first, from here rather than from the JavaScript
      // thread: when JavaScript is paused at a breakpoint, destroying the
      // agents queues Hermes's disposal on the debugger's interrupt, which
      // lets the paused thread go, so the JavaScript-thread step below can
      // run. The order of ReactInstance::unregisterFromInspector (main
      // thread) and the HermesJSRuntime teardown (JavaScript thread).
      inspector_.unregisterRuntime(targets_);
      host->runOnJsThread([this] { runtimeDelegate_.reset(); });
    } catch (const std::exception& error) {
      fatal(error.what());
    } catch (...) {
      fatal("unknown exception");
    }
  }

  /// From the host's teardown hook: JavaScript thread, Hermes alive, after
  /// every surface has stopped (QtReactHost::addTeardownHook).
  void detachOnJsThread() noexcept {
    if (detached_.exchange(true)) return;
    try {
      // Blocks on the inspector thread, which never waits on this one.
      inspector_.unregisterRuntime(targets_);
      runtimeDelegate_.reset();
    } catch (const std::exception& error) {
      fatal(error.what());
    } catch (...) {
      fatal("unknown exception");
    }
  }

 private:
  void attachReserved(QtReactHost& host) {
    facebook::jsi::Runtime* runtime = nullptr;
    // JavaScript thread: the sampling profiler binds to the thread that calls
    // registerForProfiling (hermes-interfaces.h, IHermes::registerForProfiling;
    // HermesJSRuntime::unstable_initializeOnJsThread makes the same call), and
    // HermesRuntimeTargetDelegate attaches Hermes's CDPDebugAPI to the runtime
    // (CDPDebugAPI::create), which is runtime work.
    host.runOnJsThread([&] {
      runtime = &host.runtime();
      auto& hermes = hermesRuntimeOf(*runtime);
      try {
        hermes.registerForProfiling();
      } catch (const std::exception& error) {
        // A Hermes built without the sampling profiler throws here. Debugging
        // still works; the Performance panel's JavaScript samples are empty.
        qWarning() << "Hermes sampling profiler unavailable:" << error.what();
      }
      // Non-owning (aliasing constructor with no owner): the host owns the
      // runtime and destroys it only after this registration has ended, which
      // the teardown hook below guarantees.
      runtimeDelegate_ = std::make_unique<jsinspector::HermesRuntimeTargetDelegate>(
          std::shared_ptr<facebook::jsi::Runtime>(std::shared_ptr<facebook::jsi::Runtime>(), runtime),
          hermes);
    });
    const auto executor = std::make_shared<SetupRuntimeExecutor>(host.taskQueue(), *runtime);
    try {
      targets_ = inspector_.registerRuntime(
          instanceDelegate_, *runtimeDelegate_,
          [executor](RuntimeCallback&& callback) { executor->execute(std::move(callback)); });
    } catch (...) {
      host.runOnJsThread([this] { runtimeDelegate_.reset(); });
      throw;
    }
    try {
      host.runOnJsThread([&] { executor->flush(); });
    } catch (...) {
      // Unreachable in practice (flush reports and swallows); keep the
      // invariant that a failed attach leaves nothing registered.
      inspector_.unregisterRuntime(targets_);
      host.runOnJsThread([this] { runtimeDelegate_.reset(); });
      throw;
    }
  }

  QnxInspector::Impl& inspector_;
  /// React Native's InstanceTargetDelegate has no methods to implement
  /// (InstanceTarget.h).
  jsinspector::InstanceTargetDelegate instanceDelegate_;
  /// Created and destroyed on the JavaScript thread. Outlives the targets.
  std::unique_ptr<jsinspector::HermesRuntimeTargetDelegate> runtimeDelegate_;
  /// Written once in attach; read by whichever detach runs.
  QnxInspector::Impl::Targets targets_;
  std::atomic<bool> detached_{false};
};

QnxInspectorRuntime::QnxInspectorRuntime(QnxInspector& inspector, QtReactHost& host)
    : state_(std::make_shared<State>(*inspector.impl_)), host_(&host) {
  state_->attach(host);
  try {
    // Runs during the host's teardown if this object is still alive then, so
    // no inspector work can reach a runtime that is gone. Holds the state,
    // never this object.
    host.addTeardownHook([state = state_]() { state->detachOnJsThread(); });
  } catch (...) {
    state_->detachFromGui(&host);
    throw;
  }
}

QnxInspectorRuntime::~QnxInspectorRuntime() {
  // Ends the registration while the host is alive. If the host was torn down
  // first, its teardown hook already did, and the host is not touched.
  state_->detachFromGui(host_);
}

}  // namespace rnqnx::runtime
