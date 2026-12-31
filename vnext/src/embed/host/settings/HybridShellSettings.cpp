// SPDX-License-Identifier: MIT
#include "HybridShellSettings.hpp"

#include "HostError.h"
#include "HostSettings.h"
#include "SettingsJson.h"
#include "SettingsListener.h"

#include <QJsonObject>
#include <QLatin1StringView>

#include <array>
#include <cmath>
#include <string_view>
#include <utility>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::kShellSettings;

// Arrays, not initializer lists: a namespace-scope constexpr initializer_list
// of pairs is not a constant expression for the QNX compiler.
constexpr std::array<std::pair<std::string_view, ClockFormat>, 2> kClockFormats = {
    {{"12h", ClockFormat::_12H}, {"24h", ClockFormat::_24H}}};
constexpr std::array<std::pair<std::string_view, LockDelay>, 5> kLockDelays = {{{"15-seconds", LockDelay::_15_SECONDS},
                                                                               {"30-seconds", LockDelay::_30_SECONDS},
                                                                               {"1-minute", LockDelay::_1_MINUTE},
                                                                               {"2-minutes", LockDelay::_2_MINUTES},
                                                                               {"never", LockDelay::NEVER}}};

/// The word the host knows `value` by, from a range of (name, value) pairs.
template <typename Value, typename Names>
QLatin1StringView nameOf(Value value, const Names& names) {
  for (const auto& [name, named] : names) {
    if (named == value) return QLatin1StringView(name.data(), static_cast<qsizetype>(name.size()));
  }
  throw rnqnx::embedhost::codedError("settings/out-of-range", "a value is not one the setting has");
}

/// A number the host can read back. JSON has no infinity or NaN.
double finite(double value) {
  if (!std::isfinite(value)) {
    throw rnqnx::embedhost::codedError("settings/out-of-range", "a value is not a number");
  }
  return value;
}

ShellSettingsSnapshot snapshot() {
  const rnqnx::embedhost::SettingsJson json(kShellSettings, rnqnx::embedhost::readSettings(kShellSettings));
  return ShellSettingsSnapshot(json.oneOf("clockFormat", kClockFormats), json.optionalNumber("brightnessStep"),
                               json.number("volumePercent"), json.boolean("isWheelReversed"),
                               json.oneOf("lockDelay", kLockDelays), json.boolean("isStoragePersistent"),
                               json.optionalNumber("batteryMillivolts"));
}

}  // namespace

HybridShellSettings::HybridShellSettings() : services_(rnqnx::embedhost::RootHostServices::current()) {
  rnqnx::embedhost::requireSettings(kShellSettings);
}

ShellSettingsSnapshot HybridShellSettings::getSnapshot() {
  return snapshot();
}

void HybridShellSettings::update(const ShellSettingsPatch& patch) {
  QJsonObject args;
  if (patch.clockFormat) args.insert(QLatin1StringView("clockFormat"), nameOf(*patch.clockFormat, kClockFormats));
  if (patch.brightnessStep) args.insert(QLatin1StringView("brightnessStep"), finite(*patch.brightnessStep));
  if (patch.volumePercent) args.insert(QLatin1StringView("volumePercent"), finite(*patch.volumePercent));
  if (patch.isWheelReversed) args.insert(QLatin1StringView("isWheelReversed"), *patch.isWheelReversed);
  if (patch.lockDelay) args.insert(QLatin1StringView("lockDelay"), nameOf(*patch.lockDelay, kLockDelays));
  rnqnx::embedhost::callSettings(kShellSettings, RNQNX_HOST_SETTINGS_COMMAND_UPDATE, std::move(args));
}

SettingsSubscription HybridShellSettings::addOnChangedListener(
    const Callback<void(const ShellSettingsSnapshot& /* snapshot */)>& onChanged) {
  return rnqnx::embedhost::listenToSettings(services_, kShellSettings, onChanged, &snapshot);
}

}  // namespace margelo::nitro::marathon
