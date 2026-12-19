#include "QnxDocumentsBackend.hpp"

#include <cmath>
#include <limits>
#include <mutex>
#include <stdexcept>

namespace rnqnx::nitro {

namespace {
std::mutex activeMutex;
std::shared_ptr<QnxDocumentsBackend> activeBackend;

[[noreturn]] void fail(const char* code, const std::string& reason) {
  throw std::runtime_error(std::string(code) + ": " + reason);
}
}  // namespace

QnxDocumentsBackend::QnxDocumentsBackend(std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
                                         std::shared_ptr<DocumentServices> services)
    : dispatcher_(std::move(dispatcher)), services_(std::move(services)) {}

std::shared_ptr<QnxDocumentsBackend> QnxDocumentsBackend::create(
    std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
    std::shared_ptr<DocumentServices> services) {
  if (!dispatcher || !services || !services->pick || !services->cancelPick || !services->attach ||
      !services->detach || !services->runtimeGone || !services->connect) {
    throw std::invalid_argument("QnxDocuments needs a dispatcher and complete document services");
  }
  std::shared_ptr<QnxDocumentsBackend> backend(
      new QnxDocumentsBackend(std::move(dispatcher), std::move(services)));
  backend->connect();
  std::lock_guard<std::mutex> lock(activeMutex);
  activeBackend = backend;
  return backend;
}

std::shared_ptr<QnxDocumentsBackend> QnxDocumentsBackend::active() {
  std::lock_guard<std::mutex> lock(activeMutex);
  return activeBackend;
}

void QnxDocumentsBackend::connect() {
  std::weak_ptr<QnxDocumentsBackend> weak = weak_from_this();
  // GUI thread: the event is already a copy; hop to the JavaScript thread.
  services_->connect([weak](DocumentEvent event) {
    auto self = weak.lock();
    if (!self) return;
    try {
      self->dispatcher_->runAsync([weak, event = std::move(event)]() mutable {
        auto backend = weak.lock();
        if (backend && !backend->disposed_) backend->deliver(std::move(event));
      });
    } catch (const std::exception&) {
      // The host closed its task queue during teardown; nobody is left to
      // tell. Never let the throw escape into the Qt event handler.
    }
  });
}

void QnxDocumentsBackend::teardown() {
  if (disposed_) return;
  disposed_ = true;
  // Released here, on the JavaScript thread, before the runtime goes.
  picks_.clear();
  targets_.clear();
  services_->runtimeGone();
  std::lock_guard<std::mutex> lock(activeMutex);
  if (activeBackend.get() == this) activeBackend.reset();
}

void QnxDocumentsBackend::requireLive() const {
  if (disposed_) fail("DOCUMENTS_DISPOSED", "the JavaScript runtime was torn down");
}

std::uint64_t QnxDocumentsBackend::nextId() {
  // The GUI side keys requests and targets by int.
  if (lastId_ >= static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {
    fail("DOCUMENTS_EXHAUSTED", "this runtime used every document request id");
  }
  return ++lastId_;
}

std::pair<std::uint64_t, QnxDocumentsBackend::FilesPromise> QnxDocumentsBackend::pick(
    bool multiple) {
  requireLive();
  const auto id = nextId();
  auto promise = FilesPromise::pending();
  picks_.emplace(id, promise);
  services_->pick(id, multiple);
  return {id, promise};
}

void QnxDocumentsBackend::cancelPicks(const std::vector<std::uint64_t>& ids) {
  if (disposed_) return;
  for (const auto id : ids) {
    auto found = picks_.find(id);
    if (found == picks_.end()) continue;
    auto promise = std::move(found->second);
    picks_.erase(found);
    services_->cancelPick(id);
    promise.resolve(std::vector<QnxDocumentFile>{});
  }
}

std::uint64_t QnxDocumentsBackend::addDropTarget(double tag, DropCallback listener) {
  requireLive();
  if (!std::isfinite(tag) || tag < 1 || tag > std::numeric_limits<int>::max() ||
      tag != std::floor(tag)) {
    fail("INVALID_ARGUMENT", "tag must be the positive integer of a mounted view");
  }
  const auto id = nextId();
  targets_.emplace(id, std::move(listener));
  services_->attach(id, static_cast<int>(tag));
  return id;
}

void QnxDocumentsBackend::removeDropTarget(std::uint64_t id) {
  if (disposed_) return;
  if (targets_.erase(id) > 0) services_->detach(id);
}

void QnxDocumentsBackend::deliver(DocumentEvent event) {
  if (auto pick = picks_.find(event.id); pick != picks_.end()) {
    auto promise = std::move(pick->second);
    picks_.erase(pick);
    if (event.kind == "picked") {
      promise.resolve(std::move(event.files));
    } else {
      promise.reject(std::make_exception_ptr(
          std::runtime_error("DOCUMENT_PICK_FAILED: " + event.message)));
    }
    return;
  }
  auto target = targets_.find(event.id);
  if (target == targets_.end()) return;
  // Copy: the listener may remove itself.
  const auto listener = target->second;
  // An error on a target is a failed attach; nothing is left to detach.
  if (event.kind == "error") targets_.erase(target);
  std::vector<std::string> names, uris, mimeTypes;
  for (auto& file : event.files) {
    names.push_back(std::move(file.name));
    uris.push_back(std::move(file.uri));
    mimeTypes.push_back(std::move(file.mimeType));
  }
  listener.callAndForget(std::move(event.kind), std::move(event.message), std::move(names),
                         std::move(uris), std::move(mimeTypes));
}

}  // namespace rnqnx::nitro
