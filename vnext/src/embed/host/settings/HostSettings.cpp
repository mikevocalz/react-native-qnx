// SPDX-License-Identifier: MIT
#include "HostSettings.h"

#include "HostError.h"
#include "HostTable.h"

#include <QJsonDocument>
#include <QJsonParseError>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace rnqnx::embedhost {
namespace {

/// True when the host's table is long enough to hold `member`. setTable()
/// zeroes what an older host left out, and this also refuses a table that
/// ends part of the way through the member.
template <typename Member>
bool covers(std::size_t offset, const Member&) noexcept {
  return table().struct_size >= offset + sizeof(Member);
}

bool canRead() noexcept {
  return covers(offsetof(rnqnx_embed_host, settings_read), table().settings_read) &&
         table().settings_read != nullptr;
}

bool canCall() noexcept {
  return covers(offsetof(rnqnx_embed_host, settings_call), table().settings_call) &&
         table().settings_call != nullptr;
}

std::runtime_error serviceError(const SettingsService& service, std::string_view code, std::string_view detail) {
  std::string full(service.code);
  full.append("/").append(code);
  return codedError(full, detail);
}

}  // namespace

std::runtime_error settingsRefusal(const SettingsService& service, int result) {
  switch (result) {
    case RNQNX_HOST_NOT_SAVED:
      return codedError("settings/not-saved", "the host could not save the setting; the old value still holds");
    case RNQNX_HOST_OUT_OF_RANGE:
      return codedError("settings/out-of-range", "a value is outside its documented range; nothing changed");
    case RNQNX_HOST_RADIO_OFF:
      return serviceError(service, "radio-off", "the radio is off or absent");
    case RNQNX_HOST_BUSY:
      return serviceError(service, "busy", "the radio is busy with an earlier command");
    case RNQNX_HOST_MISSING:
      return serviceError(service, "network-missing", "that network is not in the current scan");
    case RNQNX_HOST_UNREACHABLE:
      return serviceError(service, "unreachable", "the host has no such service");
    default:
      return serviceError(service, "failed", "the host refused the command; nothing changed");
  }
}

void requireSettings(const SettingsService& service) {
  char probe[1] = {0};
  // The probe is too small for any answer; only the result matters.
  if (canRead() &&
      table().settings_read(table().context, service.id, probe, sizeof probe) != RNQNX_HOST_UNREACHABLE) {
    return;
  }
  std::string detail("the host shares no ");
  detail.append(service.name);
  throw serviceError(service, "unavailable", detail);
}

QJsonObject readSettings(const SettingsService& service) {
  if (!canRead()) throw serviceError(service, "unreachable", "the host shares no settings");
  std::vector<char> json(1024);
  // The state can grow between two calls, so a second answer may not fit
  // either. Four rounds is far more than a consistent host needs. The second
  // round asks for exactly the length the host reported, so the only bound
  // is the int it reports it in: a calendar snapshot of a 1 MiB document and
  // four 1 MiB imports, escaped, is about 7 MB and fits in one more round.
  for (int round = 0; round < 4; ++round) {
    const int length = table().settings_read(table().context, service.id, json.data(), json.size());
    if (length == RNQNX_HOST_UNREACHABLE) throw serviceError(service, "unreachable", "the host has no such service");
    if (length < 0) throw serviceError(service, "failed", "the host could not report its state");
    if (static_cast<std::size_t>(length) >= json.size()) {
      json.assign(static_cast<std::size_t>(length) + 1, '\0');
      continue;
    }
    QJsonParseError problem{};
    const auto document = QJsonDocument::fromJson(QByteArray::fromRawData(json.data(), length), &problem);
    if (problem.error != QJsonParseError::NoError || !document.isObject()) {
      throw serviceError(service, "malformed", "the host's answer is not one JSON object");
    }
    return document.object();
  }
  throw serviceError(service, "failed", "the host's answer kept outgrowing the buffer it asked for");
}

int sendSettings(const SettingsService& service, std::uint32_t command, QJsonObject args) {
  if (!canCall()) throw serviceError(service, "unreachable", "the host takes no settings commands");
  QByteArray text = QJsonDocument(args).toJson(QJsonDocument::Compact);
  // Drop the object's own copy of the values before the host runs.
  args = QJsonObject();
  const int result = table().settings_call(table().context, service.id, command, text.constData());
  text.fill('\0');
  return result;
}

void callSettings(const SettingsService& service, std::uint32_t command, QJsonObject args) {
  const int result = sendSettings(service, command, std::move(args));
  if (result != RNQNX_HOST_OK) throw settingsRefusal(service, result);
}

}  // namespace rnqnx::embedhost
