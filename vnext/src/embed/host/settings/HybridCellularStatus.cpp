// SPDX-License-Identifier: MIT
#include "HybridCellularStatus.hpp"

#include "HostSettings.h"
#include "SettingsJson.h"
#include "SettingsListener.h"

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::kCellularStatus;

CellularSnapshot snapshot() {
  const rnqnx::embedhost::SettingsJson json(kCellularStatus, rnqnx::embedhost::readSettings(kCellularStatus));
  return CellularSnapshot(
      json.boolean("isModemPresent"),
      json.oneOf<CellularRegistration>("registration", {{"off", CellularRegistration::OFF},
                                                        {"starting", CellularRegistration::STARTING},
                                                        {"paused", CellularRegistration::PAUSED},
                                                        {"failed", CellularRegistration::FAILED},
                                                        {"no-sim", CellularRegistration::NO_SIM},
                                                        {"sim-locked", CellularRegistration::SIM_LOCKED},
                                                        {"searching", CellularRegistration::SEARCHING},
                                                        {"registered", CellularRegistration::REGISTERED},
                                                        {"denied", CellularRegistration::DENIED}}),
      json.number("signalLevel"), json.optionalText("operatorName"));
}

}  // namespace

HybridCellularStatus::HybridCellularStatus() : services_(rnqnx::embedhost::RootHostServices::current()) {
  rnqnx::embedhost::requireSettings(kCellularStatus);
}

CellularSnapshot HybridCellularStatus::getSnapshot() {
  return snapshot();
}

SettingsSubscription HybridCellularStatus::addOnChangedListener(
    const Callback<void(const CellularSnapshot& /* snapshot */)>& onChanged) {
  return rnqnx::embedhost::listenToSettings(services_, kCellularStatus, onChanged, &snapshot);
}

}  // namespace margelo::nitro::marathon
