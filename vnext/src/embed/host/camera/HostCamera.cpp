// SPDX-License-Identifier: MIT
#include "HostCamera.h"

#include "../HostTable.h"

namespace rnqnx::embedhost {

std::optional<rnqnx_host_camera> readCamera() {
  const auto& host = table();
  if (host.camera == nullptr) return std::nullopt;
  rnqnx_host_camera camera{};
  if (host.camera(host.context, &camera) != RNQNX_HOST_OK) return std::nullopt;
  return camera;
}

}  // namespace rnqnx::embedhost
