// SPDX-License-Identifier: MIT
#include "HostTable.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace rnqnx::embedhost {
namespace {

rnqnx_embed_host& storage() noexcept {
  static rnqnx_embed_host copy{};
  return copy;
}

}  // namespace

const rnqnx_embed_host& table() noexcept {
  return storage();
}

bool setTable(const rnqnx_embed_host* host) noexcept {
  if (host == nullptr) {
    storage() = rnqnx_embed_host{};
    return true;
  }
  if (host->struct_size < offsetof(rnqnx_embed_host, context) + sizeof(void*)) return false;
  // A host built against an older header has a shorter table: copy what it
  // has and leave the members it does not know NULL.
  rnqnx_embed_host copy{};
  const std::size_t known = std::min<std::size_t>(host->struct_size, sizeof(copy));
  std::memcpy(&copy, host, known);
  copy.struct_size = static_cast<std::uint32_t>(known);
  storage() = copy;
  return true;
}

}  // namespace rnqnx::embedhost
