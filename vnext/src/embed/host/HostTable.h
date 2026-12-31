// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/embed/rnqnx_embed_host.h"

#include <cstdint>

namespace rnqnx::embedhost {

/// The library's copy of the table the host gave rnqnx_embed_set_host(). Every
/// member an older or smaller host left out is NULL, and `features` is 0 when
/// there is no host. GUI thread only, like the functions in it.
const rnqnx_embed_host& table() noexcept;

/// Replaces the copy; NULL clears it. False when `host->struct_size` cannot
/// hold `context`, and the previous table is kept.
bool setTable(const rnqnx_embed_host* host) noexcept;

inline bool hasFeature(std::uint32_t feature) noexcept {
  return (table().features & feature) != 0;
}

}  // namespace rnqnx::embedhost
