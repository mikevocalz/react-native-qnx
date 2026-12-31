// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <memory>

namespace rnqnx::runtime {
class QtReactHost;
}

namespace rnqnx::embedhost {

/// Installs Nitro Modules (`globalThis.NitroModulesProxy`) into `host`'s
/// runtime with the classes the host table backs: marathon.MediaLibrary,
/// marathon.PhotoEditor, marathon.MediaInput, marathon.R1CameraStatus,
/// camera.CameraFactory, marathon.ShellSettings, marathon.WifiSettings,
/// marathon.BluetoothSettings, marathon.CellularStatus and
/// marathon.CalendarStore. Returns the services those objects share for this
/// app; they close when `host` tears down. Call it on the GUI thread, before
/// the bundle is evaluated.
std::shared_ptr<RootHostServices> installHostNitro(runtime::QtReactHost& host);

}  // namespace rnqnx::embedhost
