// SPDX-License-Identifier: MIT
#include "HybridCalendarStore.hpp"

#include "HostError.h"
#include "HostSettings.h"
#include "SettingsJson.h"
#include "SettingsListener.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace margelo::nitro::marathon {
namespace {

using rnqnx::embedhost::kCalendarStore;

// The limits of RNQNX_HOST_SETTINGS_COMMAND_UPDATE for the calendar. The
// host checks them too; checking here keeps a patch it would refuse from
// crossing the table at all.
constexpr std::size_t kMaxDocumentBytes = 1048576;
constexpr std::size_t kMaxReminders = 64;
constexpr std::size_t kMaxReminderCharacters = 200;

std::runtime_error outOfRange(const char* detail) {
  return rnqnx::embedhost::codedError("settings/out-of-range", detail);
}

/// Characters (Unicode code points) in UTF-8 text: every byte that does not
/// continue a sequence starts one.
std::size_t characters(const std::string& text) {
  std::size_t count = 0;
  for (const char byte : text) {
    if ((static_cast<unsigned char>(byte) & 0xC0u) != 0x80u) ++count;
  }
  return count;
}

QJsonObject reminderJson(const CalendarReminder& reminder) {
  if (!std::isfinite(reminder.atMs)) throw outOfRange("a reminder's atMs is not a finite number");
  if (characters(reminder.title) > kMaxReminderCharacters) {
    throw outOfRange("a reminder's title is longer than 200 characters");
  }
  if (characters(reminder.detail) > kMaxReminderCharacters) {
    throw outOfRange("a reminder's detail is longer than 200 characters");
  }
  return QJsonObject{{QLatin1StringView("atMs"), reminder.atMs},
                     {QLatin1StringView("title"), QString::fromStdString(reminder.title)},
                     {QLatin1StringView("detail"), QString::fromStdString(reminder.detail)}};
}

// An array, not an initializer list: see HybridShellSettings.cpp.
constexpr std::array<std::pair<std::string_view, CalendarImportOrigin>, 2> kImportOrigins = {
    {{"browser", CalendarImportOrigin::BROWSER}, {"code", CalendarImportOrigin::CODE}}};

CalendarShellEvent shellEvent(const rnqnx::embedhost::SettingsJson& json) {
  return CalendarShellEvent(json.text("date"), json.text("title"));
}

CalendarImport calendarImport(const rnqnx::embedhost::SettingsJson& json) {
  return CalendarImport(json.number("id"), json.oneOf("origin", kImportOrigins), json.text("name"),
                        json.text("text"));
}

CalendarStoreSnapshot snapshot() {
  const rnqnx::embedhost::SettingsJson json(kCalendarStore, rnqnx::embedhost::readSettings(kCalendarStore));
  std::vector<CalendarShellEvent> shellEvents;
  for (const auto& entry : json.objects("shellEvents")) shellEvents.push_back(shellEvent(entry));
  std::vector<CalendarImport> imports;
  for (const auto& entry : json.objects("imports")) imports.push_back(calendarImport(entry));
  return CalendarStoreSnapshot(json.text("document"), json.boolean("isStoragePersistent"), std::move(shellEvents),
                               std::move(imports), json.boolean("canScanCodes"));
}

std::runtime_error missingImport() {
  return rnqnx::embedhost::codedError("calendar/missing-import", "no received calendar has that id");
}

}  // namespace

HybridCalendarStore::HybridCalendarStore() : services_(rnqnx::embedhost::RootHostServices::current()) {
  rnqnx::embedhost::requireSettings(kCalendarStore);
}

CalendarStoreSnapshot HybridCalendarStore::getSnapshot() {
  return snapshot();
}

void HybridCalendarStore::update(const CalendarStorePatch& patch) {
  // Every limit is checked before anything is sent, so a refused patch
  // leaves both the document and the reminders as they were.
  if (patch.document && patch.document->size() > kMaxDocumentBytes) {
    throw outOfRange("the document is longer than 1048576 bytes");
  }
  if (patch.reminders && patch.reminders->size() > kMaxReminders) {
    throw outOfRange("there are more than 64 reminders");
  }
  QJsonObject args;
  if (patch.reminders) {
    QJsonArray reminders;
    for (const CalendarReminder& reminder : *patch.reminders) reminders.append(reminderJson(reminder));
    args.insert(QLatin1StringView("reminders"), reminders);
  }
  if (patch.document) args.insert(QLatin1StringView("document"), QString::fromStdString(*patch.document));
  // The host takes either member or both; a patch with neither has nothing
  // to save.
  if (args.isEmpty()) return;
  rnqnx::embedhost::callSettings(kCalendarStore, RNQNX_HOST_SETTINGS_COMMAND_UPDATE, std::move(args));
}

void HybridCalendarStore::scanCode() {
  const int result = rnqnx::embedhost::sendSettings(kCalendarStore, RNQNX_HOST_SETTINGS_COMMAND_SCAN);
  if (result == RNQNX_HOST_OK) return;
  if (result == RNQNX_HOST_UNREACHABLE) {
    throw rnqnx::embedhost::codedError("calendar/no-scanner", "the shell has no code scanner");
  }
  throw rnqnx::embedhost::settingsRefusal(kCalendarStore, result);
}

void HybridCalendarStore::takeImport(double id) {
  // Import ids are whole numbers from 0 up; anything else names no import.
  if (!std::isfinite(id) || id < 0 || id != std::floor(id)) throw missingImport();
  QJsonObject args;
  args.insert(QLatin1StringView("importId"), id);
  const int result =
      rnqnx::embedhost::sendSettings(kCalendarStore, RNQNX_HOST_SETTINGS_COMMAND_TAKE_IMPORT, std::move(args));
  if (result == RNQNX_HOST_OK) return;
  if (result == RNQNX_HOST_MISSING) throw missingImport();
  throw rnqnx::embedhost::settingsRefusal(kCalendarStore, result);
}

SettingsSubscription HybridCalendarStore::addOnChangedListener(
    const Callback<void(const CalendarStoreSnapshot& /* snapshot */)>& onChanged) {
  return rnqnx::embedhost::listenToSettings(services_, kCalendarStore, onChanged, &snapshot);
}

}  // namespace margelo::nitro::marathon
