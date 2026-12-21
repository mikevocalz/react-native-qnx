#include "QtDocumentServices.h"

#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include <utility>
#include <vector>

namespace rnqnx::documents {

std::shared_ptr<nitro::DocumentServices> makeDocumentServices(QtDocuments& documents,
                                                              runtime::QueuedCallTarget& gui) {
  auto services = std::make_shared<nitro::DocumentServices>();
  QtDocuments* const owner = &documents;
  runtime::QueuedCallTarget* const queue = &gui;
  // Never inline, even on the GUI thread: a call from JavaScript during an
  // unmount must not run Qt code, or an event, inside that call.
  const auto onGui = [queue](std::function<void()> work) { queue->postCall(std::move(work)); };
  // Request and target ids are below 2^31 (QnxDocumentsBackend::nextId).
  services->pick = [onGui, owner](std::uint64_t id, bool multiple) {
    onGui([owner, id, multiple] { owner->pick(static_cast<int>(id), multiple); });
  };
  services->cancelPick = [onGui, owner](std::uint64_t id) {
    onGui([owner, id] { owner->cancelPick(static_cast<int>(id)); });
  };
  services->attach = [onGui, owner](std::uint64_t id, int tag) {
    onGui([owner, id, tag] { owner->attach(static_cast<int>(id), tag); });
  };
  services->detach = [onGui, owner](std::uint64_t id) {
    onGui([owner, id] { owner->detach(static_cast<int>(id)); });
  };
  services->runtimeGone = [onGui, owner] {
    onGui([owner] {
      owner->setDeliver({});
      owner->reset();
    });
  };
  services->connect = [onGui, owner](std::function<void(nitro::DocumentEvent)> onEvent) {
    onGui([owner, onEvent = std::move(onEvent)] {
      owner->setDeliver([onEvent](int id, const QString& kind, const QString& message,
                                  const QList<LocalFile>& files) {
        nitro::DocumentEvent event{.id = static_cast<std::uint64_t>(id),
                                   .kind = kind.toStdString(),
                                   .message = message.toStdString(),
                                   .files = {}};
        event.files.reserve(static_cast<std::size_t>(files.size()));
        for (const auto& file : files) {
          event.files.push_back(nitro::QnxDocumentFile{.name = file.name.toStdString(),
                                                       .uri = file.uri.toStdString(),
                                                       .mimeType = file.mimeType.toStdString()});
        }
        onEvent(std::move(event));
      });
    });
  };
  return services;
}

}  // namespace rnqnx::documents
