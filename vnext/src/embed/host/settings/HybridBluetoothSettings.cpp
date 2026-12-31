// SPDX-License-Identifier: MIT
#include "HybridBluetoothSettings.hpp"

#include "HostSettings.h"
#include "ScanStateJson.h"
#include "SettingsJson.h"
#include "SettingsListener.h"

#include <utility>
#include <vector>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::kBluetoothSettings;

BluetoothSnapshot snapshot() {
  const rnqnx::embedhost::SettingsJson json(kBluetoothSettings,
                                            rnqnx::embedhost::readSettings(kBluetoothSettings));
  std::vector<BluetoothDevice> devices;
  for (const auto& entry : json.objects("devices")) {
    devices.push_back(BluetoothDevice(entry.text("name"), entry.text("detail")));
  }
  return BluetoothSnapshot(json.boolean("isRadioOn"), rnqnx::embedhost::scanState(json), std::move(devices));
}

}  // namespace

HybridBluetoothSettings::HybridBluetoothSettings() : services_(rnqnx::embedhost::RootHostServices::current()) {
  rnqnx::embedhost::requireSettings(kBluetoothSettings);
}

BluetoothSnapshot HybridBluetoothSettings::getSnapshot() {
  return snapshot();
}

void HybridBluetoothSettings::startScan() {
  rnqnx::embedhost::callSettings(kBluetoothSettings, RNQNX_HOST_SETTINGS_COMMAND_SCAN);
}

void HybridBluetoothSettings::releaseScan() {
  rnqnx::embedhost::callSettings(kBluetoothSettings, RNQNX_HOST_SETTINGS_COMMAND_SCAN_RELEASE);
}

SettingsSubscription HybridBluetoothSettings::addOnChangedListener(
    const Callback<void(const BluetoothSnapshot& /* snapshot */)>& onChanged) {
  return rnqnx::embedhost::listenToSettings(services_, kBluetoothSettings, onChanged, &snapshot);
}

}  // namespace margelo::nitro::marathon
