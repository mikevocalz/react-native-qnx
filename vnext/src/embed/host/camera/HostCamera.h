// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/embed/rnqnx_embed_host.h"

#include <optional>

namespace rnqnx::embedhost {

/// What the host's camera reports now, or nothing when the host lends no
/// camera or the camera did not answer. GUI thread.
std::optional<rnqnx_host_camera> readCamera();

}  // namespace rnqnx::embedhost
