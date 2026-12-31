// SPDX-License-Identifier: MIT
#pragma once

#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>

namespace rnqnx::embedhost {

/// The error a Nitro call rejects with: `code: detail`. The apps read the code
/// at the front of the message (media-shared `codeOf`) and never the prose.
inline std::runtime_error codedError(std::string_view code, std::string_view detail) {
  std::string message(code);
  message.append(": ").append(detail);
  return std::runtime_error(message);
}

inline std::exception_ptr rejection(std::string_view code, std::string_view detail) {
  return std::make_exception_ptr(codedError(code, detail));
}

}  // namespace rnqnx::embedhost
