#pragma once

// The JavaScript-thread half of the documents API: pending pick Promises and
// drop listeners, the only owners of JavaScript values. One backend per
// runtime. Every method runs on the JavaScript thread; GUI events arrive
// through the Nitro dispatcher, so no event runs JavaScript inside a call
// from JavaScript.

#include "QnxDocumentServices.hpp"
#include "QnxDocumentsTypes.hpp"

#include <NitroModules/Callback.hpp>
#include <NitroModules/Dispatcher.hpp>
#include <NitroModules/Promise.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace rnqnx::nitro {

class QnxDocumentsBackend final : public std::enable_shared_from_this<QnxDocumentsBackend> {
 public:
  // (kind, message, names, uris, mimeTypes)
  using DropCallback = margelo::nitro::Callback<void(std::string, std::string,
                                                     std::vector<std::string>,
                                                     std::vector<std::string>,
                                                     std::vector<std::string>)>;
  using FilesPromise = margelo::nitro::Promise<std::vector<QnxDocumentFile>>;

  static std::shared_ptr<QnxDocumentsBackend> create(
      std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
      std::shared_ptr<DocumentServices> services);

  // The backend of the installed runtime, or null before install and after teardown.
  static std::shared_ptr<QnxDocumentsBackend> active();

  // Runtime teardown hook (QtReactHost::addTeardownHook), on the JavaScript
  // thread: drops the Promises and listeners and tells the GUI side.
  void teardown();

  // One picker at a time per host; a second request rejects.
  std::pair<std::uint64_t, FilesPromise> pick(bool multiple);
  // Resolves each pending request with no files and closes its picker.
  void cancelPicks(const std::vector<std::uint64_t>& ids);
  std::uint64_t addDropTarget(double tag, DropCallback listener);
  // Idempotent.
  void removeDropTarget(std::uint64_t id);

 private:
  QnxDocumentsBackend(std::shared_ptr<margelo::nitro::Dispatcher> dispatcher,
                      std::shared_ptr<DocumentServices> services);
  void connect();
  void requireLive() const;
  std::uint64_t nextId();
  void deliver(DocumentEvent event);

  std::shared_ptr<margelo::nitro::Dispatcher> dispatcher_;
  std::shared_ptr<DocumentServices> services_;
  std::uint64_t lastId_{0};
  std::unordered_map<std::uint64_t, FilesPromise> picks_;
  std::unordered_map<std::uint64_t, DropCallback> targets_;
  bool disposed_{false};
};

}  // namespace rnqnx::nitro
