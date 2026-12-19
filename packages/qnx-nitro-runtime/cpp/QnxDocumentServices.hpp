#pragma once

// What the Nitro documents adapter needs from the GUI side, injected at
// install time. No Qt and no Nitro here. The GUI-side implementation
// (vnext/src/documents/QtDocumentServices) copies every call onto the GUI
// thread and returns at once, so a call made from JavaScript never runs Qt
// code on the JavaScript thread and never calls back into JavaScript. The
// adapter posts every event back through the Nitro dispatcher.

#include "QnxDocumentsTypes.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace rnqnx::nitro {

struct DocumentEvent {
  std::uint64_t id{0};
  // "picked" or "error" for a pick request; "enter", "leave", "drop" or
  // "error" for a drop target.
  std::string kind;
  std::string message;
  std::vector<QnxDocumentFile> files;
};

struct DocumentServices {
  std::function<void(std::uint64_t id, bool multiple)> pick;
  std::function<void(std::uint64_t id)> cancelPick;
  std::function<void(std::uint64_t id, int tag)> attach;
  std::function<void(std::uint64_t id)> detach;
  // The JavaScript runtime is gone: close the picker and remove every drop target.
  std::function<void()> runtimeGone;
  // Sets the GUI-thread receiver of every event. Called again for each
  // runtime; a later call replaces the receiver.
  std::function<void(std::function<void(DocumentEvent)> onEvent)> connect;
};

}  // namespace rnqnx::nitro
