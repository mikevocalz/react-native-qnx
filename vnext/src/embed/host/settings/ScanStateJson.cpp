// SPDX-License-Identifier: MIT
#include "ScanStateJson.h"

namespace rnqnx::embedhost {

margelo::nitro::marathon::ScanState scanState(const SettingsJson& snapshot) {
  using margelo::nitro::marathon::ScanState;
  return snapshot.oneOf<ScanState>("scan", {{"idle", ScanState::IDLE},
                                            {"scanning", ScanState::SCANNING},
                                            {"results", ScanState::RESULTS},
                                            {"failed", ScanState::FAILED}});
}

}  // namespace rnqnx::embedhost
