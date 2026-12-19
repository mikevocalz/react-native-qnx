#pragma once

// Structs of the QnxDocuments spec (specs/QnxDocuments.nitro.ts). Field names
// and order follow the spec; the generated binding converts them by name and
// its static_asserts fail the build when a signature drifts. No Qt, no Nitro.

#include <string>

namespace rnqnx::nitro {

struct QnxDocumentFile {
  std::string name;
  std::string uri;
  std::string mimeType;
};

}  // namespace rnqnx::nitro
