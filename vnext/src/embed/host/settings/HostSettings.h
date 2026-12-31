// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/embed/rnqnx_embed_host.h"

#include <QByteArray>
#include <QJsonObject>

#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace rnqnx::embedhost {

/// One of the host's settings services (RNQNX_HOST_SETTINGS_*), with the
/// first half of the codes its errors carry (`wifi` in `wifi/busy`) and the
/// words an error message names it by.
struct SettingsService {
  std::uint32_t id;
  std::string_view code;
  std::string_view name;
};

inline constexpr SettingsService kShellSettings{RNQNX_HOST_SETTINGS_SHELL, "settings", "shell settings"};
inline constexpr SettingsService kWifiSettings{RNQNX_HOST_SETTINGS_WIFI, "wifi", "Wi-Fi settings"};
inline constexpr SettingsService kBluetoothSettings{RNQNX_HOST_SETTINGS_BLUETOOTH, "bluetooth",
                                                    "Bluetooth settings"};
inline constexpr SettingsService kCellularStatus{RNQNX_HOST_SETTINGS_CELLULAR, "cellular", "cellular status"};
inline constexpr SettingsService kCalendarStore{RNQNX_HOST_SETTINGS_CALENDAR, "calendar", "calendar store"};

/// Throws `<code>/unavailable` unless the host shares `service`: its table
/// reaches settings_read, the member is set, and the host does not answer
/// RNQNX_HOST_UNREACHABLE for the service. A Nitro constructor calls it, so
/// an app sees a service the host lacks as a class that cannot be built.
void requireSettings(const SettingsService& service);

/// What settings_read reports for `service`. Throws `<code>/unreachable`
/// when the host has no answer and `<code>/malformed` when the answer is not
/// one JSON object.
QJsonObject readSettings(const SettingsService& service);

/// Runs one RNQNX_HOST_SETTINGS_COMMAND_* with `args` as its JSON object and
/// returns the host's result. Throws `<code>/unreachable` when the host takes
/// no settings commands. `args` is handled as callSettings() handles it.
int sendSettings(const SettingsService& service, std::uint32_t command, QJsonObject args = {});

/// The error a command of `service` throws for the host's `result`:
/// `settings/not-saved`, `settings/out-of-range` or a code of the service.
std::runtime_error settingsRefusal(const SettingsService& service, int result);

/// Runs one RNQNX_HOST_SETTINGS_COMMAND_* with `args` as its JSON object and
/// throws settingsRefusal() for a refusal. `args` can hold a passphrase: the
/// text handed to the host is overwritten and the object dropped before this
/// returns, and neither appears in a log or a message.
void callSettings(const SettingsService& service, std::uint32_t command, QJsonObject args = {});

}  // namespace rnqnx::embedhost
