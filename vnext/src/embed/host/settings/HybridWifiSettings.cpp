// SPDX-License-Identifier: MIT
#include "HybridWifiSettings.hpp"

#include "HostError.h"
#include "HostSettings.h"
#include "ScanStateJson.h"
#include "SettingsJson.h"
#include "SettingsListener.h"

#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>

#include <cmath>
#include <utility>
#include <vector>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::kWifiSettings;

WifiNetwork network(const rnqnx::embedhost::SettingsJson& json) {
  return WifiNetwork(json.number("id"), json.text("name"), json.text("detail"), json.boolean("isJoinable"),
                     json.boolean("isSecured"));
}

WifiSnapshot snapshot() {
  const rnqnx::embedhost::SettingsJson json(kWifiSettings, rnqnx::embedhost::readSettings(kWifiSettings));
  std::vector<WifiNetwork> networks;
  for (const auto& entry : json.objects("networks")) networks.push_back(network(entry));
  return WifiSnapshot(json.boolean("isRadioOn"), rnqnx::embedhost::scanState(json), std::move(networks),
                      json.optionalText("connectedName"),
                      json.oneOf<WifiJoinState>("join", {{"idle", WifiJoinState::IDLE},
                                                         {"joining", WifiJoinState::JOINING},
                                                         {"joined", WifiJoinState::JOINED},
                                                         {"wrong-passphrase", WifiJoinState::WRONG_PASSPHRASE},
                                                         {"failed", WifiJoinState::FAILED}}));
}

}  // namespace

HybridWifiSettings::HybridWifiSettings() : services_(rnqnx::embedhost::RootHostServices::current()) {
  rnqnx::embedhost::requireSettings(kWifiSettings);
}

WifiSnapshot HybridWifiSettings::getSnapshot() {
  return snapshot();
}

void HybridWifiSettings::startScan() {
  rnqnx::embedhost::callSettings(kWifiSettings, RNQNX_HOST_SETTINGS_COMMAND_SCAN);
}

void HybridWifiSettings::releaseScan() {
  rnqnx::embedhost::callSettings(kWifiSettings, RNQNX_HOST_SETTINGS_COMMAND_SCAN_RELEASE);
}

void HybridWifiSettings::join(double networkId, const std::string& passphrase) {
  // Scan rows are whole numbers from 0 up; anything else is in no scan.
  if (!std::isfinite(networkId) || networkId < 0 || networkId != std::floor(networkId)) {
    throw rnqnx::embedhost::codedError("wifi/network-missing", "that network is not in the current scan");
  }
  QJsonObject args;
  args.insert(QLatin1StringView("networkId"), networkId);
  args.insert(QLatin1StringView("passphrase"), QString::fromStdString(passphrase));
  rnqnx::embedhost::callSettings(kWifiSettings, RNQNX_HOST_SETTINGS_COMMAND_JOIN, std::move(args));
}

void HybridWifiSettings::cancelJoin() {
  rnqnx::embedhost::callSettings(kWifiSettings, RNQNX_HOST_SETTINGS_COMMAND_JOIN_CANCEL);
}

SettingsSubscription HybridWifiSettings::addOnChangedListener(
    const Callback<void(const WifiSnapshot& /* snapshot */)>& onChanged) {
  return rnqnx::embedhost::listenToSettings(services_, kWifiSettings, onChanged, &snapshot);
}

}  // namespace margelo::nitro::marathon
