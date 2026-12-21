#pragma once

// HybridClass for the Qt document picker and file drops. Thin: every call
// forwards to the backend of the installed runtime (QnxDocumentsBackend).
// Spec: specs/QnxDocuments.nitro.ts.

#include "QnxDocumentsBackend.hpp"

#include <NitroModules/HybridClass.hpp>
#include <NitroModules/HybridObject.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rnqnx::nitro {

class QnxDocuments final : public margelo::nitro::HybridObject {
 public:
  QnxDocuments() = default;

  struct Class {
    using Base = margelo::nitro::HybridObject::Class;
    static constexpr const char* name = "QnxDocuments";
    static const std::shared_ptr<const margelo::nitro::HybridClass>& get();
  };

  // Throws `DOCUMENTS_UNAVAILABLE: ...` when no backend is installed.
  static std::shared_ptr<QnxDocuments> create();

  margelo::nitro::Promise<std::vector<QnxDocumentFile>> pick(bool multiple);
  // Resolves this object's unfinished picks with no files.
  void cancelPicks();
  double addDropTarget(
      double tag,
      margelo::nitro::Callback<void(std::string, std::string, std::vector<std::string>,
                                    std::vector<std::string>, std::vector<std::string>)>
          listener);
  void removeDropTarget(double id);

 protected:
  const std::shared_ptr<const margelo::nitro::HybridClass>& getHybridClass() override {
    return Class::get();
  }

 private:
  std::shared_ptr<QnxDocumentsBackend> backend() const;
  std::vector<std::uint64_t> picks_;
};

}  // namespace rnqnx::nitro
