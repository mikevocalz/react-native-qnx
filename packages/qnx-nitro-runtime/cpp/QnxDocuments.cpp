#include "QnxDocuments.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace rnqnx::nitro {

std::shared_ptr<QnxDocuments> QnxDocuments::create() {
  if (!QnxDocumentsBackend::active()) {
    throw std::runtime_error(
        "DOCUMENTS_UNAVAILABLE: the host installed no document services (built without "
        "RNQNX_ENABLE_QT_DOCUMENTS, or a Marathon host)");
  }
  return std::make_shared<QnxDocuments>();
}

std::shared_ptr<QnxDocumentsBackend> QnxDocuments::backend() const {
  auto backend = QnxDocumentsBackend::active();
  if (!backend) throw std::runtime_error("DOCUMENTS_DISPOSED: the JavaScript runtime was torn down");
  return backend;
}

margelo::nitro::Promise<std::vector<QnxDocumentFile>> QnxDocuments::pick(bool multiple) {
  auto [id, promise] = backend()->pick(multiple);
  picks_.push_back(id);
  return promise;
}

void QnxDocuments::cancelPicks() {
  const auto ids = std::exchange(picks_, {});
  // After teardown nothing is pending; the call is idempotent.
  if (auto backend = QnxDocumentsBackend::active()) backend->cancelPicks(ids);
}

double QnxDocuments::addDropTarget(
    double tag,
    margelo::nitro::Callback<void(std::string, std::string, std::vector<std::string>,
                                  std::vector<std::string>, std::vector<std::string>)>
        listener) {
  return static_cast<double>(backend()->addDropTarget(tag, std::move(listener)));
}

void QnxDocuments::removeDropTarget(double id) {
  // Ids are positive integers below 2^31; anything else names no target.
  if (!(id >= 1 && id <= 2147483647.0) || id != std::floor(id)) return;
  if (auto backend = QnxDocumentsBackend::active()) {
    backend->removeDropTarget(static_cast<std::uint64_t>(id));
  }
}

}  // namespace rnqnx::nitro
