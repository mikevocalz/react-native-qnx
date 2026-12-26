#include "QnxNitroRuntime.hpp"
#include "QnxDocuments.hpp"
#include "QnxPlatformInfo.hpp"
#include "QnxWindows.hpp"

#include <NitroModules/HybridClassRegistry.hpp>
#include <NitroModules/InstallNitro.hpp>
#include <algorithm>
#include <condition_variable>
#include <list>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>

namespace rnqnx::nitro {

namespace {

struct PackageRegistry {
  std::mutex mutex;
  std::condition_variable idle;
  std::thread::id runner;
  std::list<NitroPackageRegistrar> pending;
  std::list<NitroPackageRegistrar> registered;
};

PackageRegistry& packageRegistry() {
  static PackageRegistry registry;
  return registry;
}

// Runs each queued registrar once. A registrar that throws stays queued, so
// the error reaches the host and a later install retries it.
void runPackageRegistrars() {
  auto& registry = packageRegistry();
  std::unique_lock lock(registry.mutex);
  const auto caller = std::this_thread::get_id();
  if (registry.runner == caller) {
    throw std::logic_error("Nitro package registration cannot recursively install a runtime");
  }
  registry.idle.wait(lock, [&] { return registry.runner == std::thread::id{}; });
  registry.runner = caller;

  // Serialize registration, not the callbacks themselves. A registrar can
  // enqueue another package without deadlocking on the registry mutex.
  const auto releaseRunner = [&] {
    if (!lock.owns_lock()) lock.lock();
    registry.runner = {};
    lock.unlock();
    registry.idle.notify_all();
  };
  try {
    while (!registry.pending.empty()) {
      const NitroPackageRegistrar registrar = registry.pending.front();
      lock.unlock();
      registrar();
      lock.lock();
      // A splice cannot allocate after a registrar has succeeded.
      registry.registered.splice(registry.registered.end(), registry.pending,
                                  registry.pending.begin());
    }
  } catch (...) {
    releaseRunner();
    throw;
  }
  releaseRunner();
}

} // namespace

void registerNitroPackage(NitroPackageRegistrar registrar) {
  if (registrar == nullptr) {
    throw std::invalid_argument("registerNitroPackage needs a registrar function");
  }
  auto& registry = packageRegistry();
  std::lock_guard lock(registry.mutex);
  const auto known = [registrar](const std::list<NitroPackageRegistrar>& list) {
    return std::find(list.begin(), list.end(), registrar) != list.end();
  };
  if (!known(registry.pending) && !known(registry.registered)) {
    registry.pending.push_back(registrar);
  }
}

void installQnxNitroRuntime(facebook::jsi::Runtime& runtime) {
  // Nitro v1 changed the global registry from HybridObject constructors to
  // immutable HybridClass descriptors, with real JavaScript constructors.
  if (!margelo::nitro::HybridClassRegistry::hasHybridClass("QnxPlatformInfo")) {
    margelo::nitro::HybridClassRegistry::registerHybridClass(
        "QnxPlatformInfo", QnxPlatformInfo::Class::get());
  }
  runPackageRegistrars();

  // This overload intentionally installs no dispatcher. Async hosts must use
  // the owned-dispatcher overload before exposing Promises or callbacks.
  margelo::nitro::install(runtime);
}

void installQnxNitroRuntime(
    facebook::jsi::Runtime& runtime,
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher) {
  if (!dispatcher) {
    throw std::invalid_argument("QNX async Nitro requires an owned JS dispatcher");
  }
  installQnxNitroRuntime(runtime);
  margelo::nitro::Dispatcher::installRuntimeGlobalDispatcher(
      runtime, std::move(dispatcher));
}

std::shared_ptr<QnxWindowsBackend> installQnxWindows(
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
    std::shared_ptr<WindowServices> services) {
  if (!margelo::nitro::HybridClassRegistry::hasHybridClass("QnxWindows")) {
    margelo::nitro::HybridClassRegistry::registerHybridClass("QnxWindows",
                                                             QnxWindows::Class::get());
  }
  return QnxWindowsBackend::create(std::move(dispatcher), std::move(services));
}

std::shared_ptr<QnxDocumentsBackend> installQnxDocuments(
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
    std::shared_ptr<DocumentServices> services) {
  if (!margelo::nitro::HybridClassRegistry::hasHybridClass("QnxDocuments")) {
    margelo::nitro::HybridClassRegistry::registerHybridClass("QnxDocuments",
                                                             QnxDocuments::Class::get());
  }
  return QnxDocumentsBackend::create(std::move(dispatcher), std::move(services));
}

} // namespace rnqnx::nitro
