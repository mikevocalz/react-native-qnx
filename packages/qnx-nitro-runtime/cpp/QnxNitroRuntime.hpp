#pragma once

#include <jsi/jsi.h>
#include <memory>

namespace margelo::nitro {
class Dispatcher;
}

namespace rnqnx::nitro {

class QnxDocumentsBackend;
class QnxWindowsBackend;
struct DocumentServices;
struct WindowServices;

// A third-party Nitro package built from nitrogen's C++ output
// (cmake/RnqnxNitroPackage.cmake) provides
// rnqnx::nitro::packages::register<Module>(). The host passes it here before
// installQnxNitroRuntime, which runs every registrar once per process before
// margelo::nitro::install. Registering the same function twice is a no-op.
// Thread-safe; registrars run on the thread that calls installQnxNitroRuntime.
using NitroPackageRegistrar = void (*)();
void registerNitroPackage(NitroPackageRegistrar registrar);

void installQnxNitroRuntime(facebook::jsi::Runtime& runtime);
void installQnxNitroRuntime(
    facebook::jsi::Runtime& runtime,
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher);

// Registers the QnxWindows HybridClass and connects it to the host's window
// services. Call after the dispatcher overload above, on the JavaScript
// thread. Returns the backend; the host calls teardown() on it from its
// QtReactHost teardown hook, before Hermes is destroyed. A host built without
// window chrome never calls this, and `new QnxWindows()` then rejects with
// WINDOWS_UNAVAILABLE.
std::shared_ptr<QnxWindowsBackend> installQnxWindows(
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
    std::shared_ptr<WindowServices> services);

// Registers the QnxDocuments HybridClass and connects it to the host's Qt
// document services. Call after the dispatcher overload above, on the
// JavaScript thread. The host calls teardown() on the result from its
// QtReactHost teardown hook. A host built without RNQNX_ENABLE_QT_DOCUMENTS
// never calls this, and `new QnxDocuments()` then throws DOCUMENTS_UNAVAILABLE.
std::shared_ptr<QnxDocumentsBackend> installQnxDocuments(
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
    std::shared_ptr<DocumentServices> services);

} // namespace rnqnx::nitro
