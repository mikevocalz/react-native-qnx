// SPDX-License-Identifier: MIT
// Gives librnqnx-embed a fake host that shares its settings (settings_read
// and settings_call of rnqnx_embed_host.h), mounts apps/rn-playground/
// embed-settings-fixture.js, and checks what the app's five Nitro objects
// (four settings and the calendar store) did: from the squares the app draws (one per check, green when it passed)
// and from the calls the fake host received.
//
// Host evidence under QT_QPA_PLATFORM=offscreen and QT_QUICK_BACKEND=software;
// it proves nothing about the R1 itself.

#include "react-native-qnx/embed/rnqnx_embed_host.h"
#include "react-native-qnx/embed/rnqnx_embed_loader.h"

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QThread>
#include <QTimer>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

namespace {

int g_failures = 0;

void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  std::fflush(stdout);
  if (!ok) ++g_failures;
}

void wait(int ms) {
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}

const QColor kPass(0x00, 0xff, 0x00);
const QColor kFail(0xff, 0x00, 0x00);
constexpr QPoint kSlot(20, 20);

// Squares of the fixture's CHECKS, by index.
enum Check {
  kNitro,
  kShell,
  kWifi,
  kBluetooth,
  kCellular,
  kUpdate,
  kJoin,
  kCodes,
  kEvent,
  kUnavailable,
  kCalendar,
  kCalendarUpdate,
  kCalendarRange,
  kCalendarNotSaved,
  kCalendarEvent,
  kCalendarMissing,
  kCalendarScan,
  kCalendarImports
};

// What the calendar document may hold at most, and the fixture's
// LONGEST_DOCUMENT: 16 bytes of UTF-8, 65536 times.
constexpr int kMaxDocumentBytes = 1048576;

QString longestDocument() {
  return QString::fromUtf8("xab \"c\" \\ caf\xc3\xa9\n").repeated(65536);
}

// The fixture's IMPORT_TEXT: 1048576 bytes, a quarter of them escaped in JSON.
QString importText() {
  return QStringLiteral("XSUMMARY:\"a\\b\"\r\n").repeated(65536);
}

QPoint squareCentre(int index) {
  return kSlot + QPoint(4 + index * 20 + 8, 4 + 8);
}

QColor pixel(QQuickWindow& window, QPoint at) {
  const QImage frame = window.grabWindow();
  const qreal dpr = frame.devicePixelRatio();
  return frame.pixelColor(QPoint(qRound(at.x() * dpr), qRound(at.y() * dpr)));
}

bool waitForPixel(QQuickWindow& window, QPoint at, const QColor& expected, int timeoutMs = 5000) {
  QElapsedTimer timer;
  timer.start();
  while (timer.elapsed() < timeoutMs) {
    if (pixel(window, at) == expected) return true;
    wait(30);
  }
  return pixel(window, at) == expected;
}

struct Call {
  uint32_t service;
  uint32_t command;
  QByteArray args;
};

/// The host side of the settings members: one JSON object per service, a
/// shell update that is saved once and refused after that, a calendar update
/// that is refused the fourth time, a code scanner that opens once, a Wi-Fi
/// radio that is off for scans and a Bluetooth radio that is busy.
struct FakeHost {
  rnqnx_embed_api* api{nullptr};
  std::map<uint32_t, QJsonObject> state;
  std::vector<Call> calls;
  QJsonArray reminders;
  int reads{0};
  int readsThatDidNotFit{0};
  int calendarReadsThatDidNotFit{0};
  size_t largestCalendarBuffer{0};
  int updates{0};
  int calendarUpdates{0};
  int calendarScans{0};
  bool calledOffGuiThread{false};
};

FakeHost& self(void* context) {
  auto& host = *static_cast<FakeHost*>(context);
  if (QThread::currentThread() != QCoreApplication::instance()->thread()) host.calledOffGuiThread = true;
  return host;
}

int fakeSettingsRead(void* context, uint32_t service, char* json, size_t length) {
  auto& host = self(context);
  ++host.reads;
  const auto found = host.state.find(service);
  if (found == host.state.end()) return RNQNX_HOST_UNREACHABLE;
  const QByteArray text = QJsonDocument(found->second).toJson(QJsonDocument::Compact);
  if (service == RNQNX_HOST_SETTINGS_CALENDAR && length > host.largestCalendarBuffer) {
    host.largestCalendarBuffer = length;
  }
  if (static_cast<size_t>(text.size()) >= length) {
    ++host.readsThatDidNotFit;
    if (service == RNQNX_HOST_SETTINGS_CALENDAR) ++host.calendarReadsThatDidNotFit;
    return static_cast<int>(text.size());
  }
  std::memcpy(json, text.constData(), static_cast<size_t>(text.size()) + 1);
  return static_cast<int>(text.size());
}

int fakeSettingsCall(void* context, uint32_t service, uint32_t command, const char* args) {
  auto& host = self(context);
  host.calls.push_back(Call{service, command, QByteArray(args)});
  if (service == RNQNX_HOST_SETTINGS_CALENDAR && command == RNQNX_HOST_SETTINGS_COMMAND_UPDATE) {
    if (++host.calendarUpdates == 4) return RNQNX_HOST_NOT_SAVED;
    const QJsonObject patch = QJsonDocument::fromJson(QByteArray(args)).object();
    if (patch.contains("document")) {
      host.state[RNQNX_HOST_SETTINGS_CALENDAR].insert("document", patch.value("document"));
    }
    if (patch.contains("reminders")) host.reminders = patch.value("reminders").toArray();
    host.api->host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CALENDAR, 0);
    return RNQNX_HOST_OK;
  }
  if (service == RNQNX_HOST_SETTINGS_CALENDAR && command == RNQNX_HOST_SETTINGS_COMMAND_SCAN) {
    return ++host.calendarScans == 1 ? RNQNX_HOST_OK : RNQNX_HOST_UNREACHABLE;
  }
  if (service == RNQNX_HOST_SETTINGS_CALENDAR && command == RNQNX_HOST_SETTINGS_COMMAND_TAKE_IMPORT) {
    const QJsonValue id = QJsonDocument::fromJson(QByteArray(args)).object().value("importId");
    QJsonObject& calendar = host.state[RNQNX_HOST_SETTINGS_CALENDAR];
    QJsonArray imports = calendar.value("imports").toArray();
    for (qsizetype index = 0; index < imports.size(); ++index) {
      if (imports.at(index).toObject().value("id") != id) continue;
      imports.removeAt(index);
      calendar.insert("imports", imports);
      host.api->host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CALENDAR, 0);
      return RNQNX_HOST_OK;
    }
    return RNQNX_HOST_MISSING;
  }
  if (command == RNQNX_HOST_SETTINGS_COMMAND_UPDATE) {
    if (++host.updates > 1) return RNQNX_HOST_NOT_SAVED;
    const QJsonObject patch = QJsonDocument::fromJson(QByteArray(args)).object();
    QJsonObject& shell = host.state[RNQNX_HOST_SETTINGS_SHELL];
    for (auto member = patch.begin(); member != patch.end(); ++member) shell.insert(member.key(), member.value());
    // A host may report the change before its own call returns.
    host.api->host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_SHELL, 0);
    return RNQNX_HOST_OK;
  }
  if (command == RNQNX_HOST_SETTINGS_COMMAND_SCAN) {
    return service == RNQNX_HOST_SETTINGS_WIFI ? RNQNX_HOST_RADIO_OFF : RNQNX_HOST_BUSY;
  }
  return RNQNX_HOST_OK;
}

QJsonObject argsOf(const Call& call) {
  return QJsonDocument::fromJson(call.args).object();
}

constexpr const char* kSceneQml = R"(
import QtQuick
Rectangle {
  width: 420; height: 80
  color: "#000000"
  Item { objectName: "slot"; x: 20; y: 20; width: 380; height: 40 }
}
)";

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  char error[512] = {0};
  rnqnx_embed_api api{};
  if (rnqnx_embed_load(RNQNX_EMBED_LIBRARY, &api, error, sizeof error) != 0) {
    std::printf("FAIL loading %s: %s\n", RNQNX_EMBED_LIBRARY, error);
    return 1;
  }
  if (api.set_host == nullptr || api.host_event == nullptr) {
    std::printf("FAIL the library exports no rnqnx_embed_set_host or rnqnx_embed_host_event\n");
    return 1;
  }

  FakeHost fake;
  fake.api = &api;
  // No batteryMillivolts and no connectedName: the host has neither to report.
  fake.state[RNQNX_HOST_SETTINGS_SHELL] = QJsonObject{
      {"clockFormat", "12h"},   {"brightnessStep", 3},        {"volumePercent", 40},
      {"isWheelReversed", false}, {"lockDelay", "2-minutes"}, {"isStoragePersistent", true}};
  fake.state[RNQNX_HOST_SETTINGS_WIFI] = QJsonObject{
      {"isRadioOn", true},
      {"scan", "results"},
      {"networks",
       QJsonArray{QJsonObject{{"id", 0},
                              {"name", "Workshop"},
                              {"detail", "5 GHz   Secured   -61 dBm"},
                              {"isJoinable", true},
                              {"isSecured", true}},
                  QJsonObject{{"id", 1},
                              {"name", QString::fromUtf8("Caf\xc3\xa9 \"Guest\"")},
                              {"detail", QString(1100, QLatin1Char('x'))},
                              {"isJoinable", true},
                              {"isSecured", false}}}},
      {"join", "idle"}};
  fake.state[RNQNX_HOST_SETTINGS_BLUETOOTH] = QJsonObject{
      {"isRadioOn", true},
      {"scan", "idle"},
      {"devices", QJsonArray{QJsonObject{{"name", "Headphones"}, {"detail", "Public   -50 dBm"}}}}};
  fake.state[RNQNX_HOST_SETTINGS_CELLULAR] = QJsonObject{{"isModemPresent", true},
                                                         {"registration", "registered"},
                                                         {"signalLevel", 3},
                                                         {"operatorName", "Marathon Mobile"}};
  const QString longest = longestDocument();
  const QString imported = importText();
  const auto calendarImport = [&imported](int id, const char* origin, const QString& name) {
    return QJsonObject{{"id", id}, {"origin", origin}, {"name", name}, {"text", imported}};
  };
  fake.state[RNQNX_HOST_SETTINGS_CALENDAR] = QJsonObject{
      {"document", longest},
      {"isStoragePersistent", false},
      {"imports", QJsonArray{calendarImport(7, "browser", "dentist.ics"),
                             calendarImport(8, "code", QString::fromUtf8("Caf\xc3\xa9 \"night\".ics")),
                             calendarImport(9, "browser", "team.ics"), calendarImport(10, "code", "gym.ics")}},
      {"canScanCodes", true},
      {"shellEvents", QJsonArray{QJsonObject{{"date", "2027-01-04"}, {"title", "Dentist"}},
                                 QJsonObject{{"date", "2027-01-09"},
                                             {"title", QString::fromUtf8("Caf\xc3\xa9 \"night\"")}}}}};
  const size_t fullCalendarSnapshot = static_cast<size_t>(
      QJsonDocument(fake.state[RNQNX_HOST_SETTINGS_CALENDAR]).toJson(QJsonDocument::Compact).size());

  rnqnx_embed_host table{};
  table.struct_size = sizeof(table);
  table.context = &fake;
  table.settings_read = fakeSettingsRead;
  table.settings_call = fakeSettingsCall;
  check(api.set_host(&table) == 0, "the host table is accepted");

  QQuickWindow window;
  QQmlEngine engine;
  QQmlComponent component(&engine);
  component.setData(QByteArray(kSceneQml), QUrl());
  std::unique_ptr<QQuickItem> scene(qobject_cast<QQuickItem*>(component.create()));
  if (!scene) {
    std::printf("FAIL host scene: %s\n", qPrintable(component.errorString()));
    return 1;
  }
  scene->setParentItem(window.contentItem());
  window.resize(420, 80);
  window.show();
  auto* slot = scene->findChild<QQuickItem*>(QStringLiteral("slot"));
  wait(50);
  const auto passed = [&](Check index) { return waitForPixel(window, squareCentre(index), kPass); };

  {
    rnqnx_embed_root* root =
        api.create(slot, RNQNX_EMBED_SETTINGS_FIXTURE_BUNDLE, "EmbedSettingsFixture", nullptr, error, sizeof error);
    check(root != nullptr, "the settings fixture mounts");
    if (root == nullptr) {
      std::printf("  create said: %s\n", error);
      return 1;
    }

    check(longest.toUtf8().size() == kMaxDocumentBytes && imported.toUtf8().size() == kMaxDocumentBytes,
          "the longest document and each import are 1048576 bytes of UTF-8");
    check(passed(kNitro), "all four settings classes construct");
    check(passed(kShell), "ShellSettings parses the snapshot and reports the absent batteryMillivolts as undefined");
    check(passed(kWifi), "WifiSettings parses two networks and reports the absent connectedName as undefined");
    check(fake.readsThatDidNotFit > 0, "a snapshot longer than the first buffer was read again with a larger one");
    check(passed(kBluetooth), "BluetoothSettings parses the snapshot");
    check(passed(kCellular), "CellularStatus parses the snapshot");

    check(passed(kUpdate), "update saves the patch, and a refused update throws settings/not-saved");
    std::vector<Call> updates;
    for (const Call& call : fake.calls) {
      if (call.service == RNQNX_HOST_SETTINGS_SHELL && call.command == RNQNX_HOST_SETTINGS_COMMAND_UPDATE) {
        updates.push_back(call);
      }
    }
    check(updates.size() == 2 && updates[0].service == RNQNX_HOST_SETTINGS_SHELL &&
              argsOf(updates[0]) == QJsonObject{{"volumePercent", 55}, {"isWheelReversed", true}} &&
              argsOf(updates[1]) == QJsonObject{{"clockFormat", "24h"}, {"lockDelay", "never"}},
          "the host was given each patch as a JSON object holding only the members that were set");

    check(passed(kJoin), "join returns when the host takes the command");
    const Call* join = nullptr;
    for (const Call& call : fake.calls) {
      if (call.command == RNQNX_HOST_SETTINGS_COMMAND_JOIN) join = &call;
    }
    check(join != nullptr && join->service == RNQNX_HOST_SETTINGS_WIFI && argsOf(*join).size() == 2 &&
              argsOf(*join).value("networkId").toInt(-1) == 1 &&
              argsOf(*join).value("passphrase").toString() == QString::fromUtf8("p\"a\\ss w\xc3\xb6rd"),
          "the host was given the network id and the passphrase with its quote and backslash intact");

    check(passed(kCodes), "a radio that is off or busy throws wifi/radio-off and bluetooth/busy");

    // The modem gains a bar, the Wi-Fi radio reports something, the modem
    // loses two bars. Each listener call is its own JavaScript task.
    fake.state[RNQNX_HOST_SETTINGS_CELLULAR].insert("signalLevel", 4);
    api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CELLULAR, 0);
    wait(100);
    api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_WIFI, 0);
    wait(100);
    fake.state[RNQNX_HOST_SETTINGS_CELLULAR].insert("signalLevel", 2);
    fake.state[RNQNX_HOST_SETTINGS_CELLULAR].insert("registration", "sim-locked");
    api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CELLULAR, 0);
    check(passed(kEvent),
          "a settings event reaches the listeners of its service only, a removed listener hears no more, and a "
          "SIM that asks for its PIN reads sim-locked");

    check(passed(kCalendar),
          "CalendarStore parses the snapshot: a 1048576-byte document, the shell's events and four 1048576-byte "
          "imports in order");
    std::printf("  the calendar snapshot with four imports is %zu bytes of JSON\n", fullCalendarSnapshot);
    check(fullCalendarSnapshot > static_cast<size_t>(6 * kMaxDocumentBytes) && fake.calendarReadsThatDidNotFit > 0 &&
              fake.largestCalendarBuffer > fullCalendarSnapshot,
          "a snapshot of more than 6 MiB was read again with a buffer that held it");
    check(passed(kCalendarUpdate), "update saves a document, reminders, and a document of exactly 1048576 bytes");
    check(passed(kCalendarRange), "a patch outside the limits throws settings/out-of-range");
    check(passed(kCalendarNotSaved), "a refused calendar update throws settings/not-saved and the document holds");

    std::vector<QJsonObject> calendarUpdates;
    for (const Call& call : fake.calls) {
      if (call.service == RNQNX_HOST_SETTINGS_CALENDAR && call.command == RNQNX_HOST_SETTINGS_COMMAND_UPDATE) {
        calendarUpdates.push_back(argsOf(call));
      }
    }
    const QJsonArray firstReminders{
        QJsonObject{{"atMs", 1798794000000.0}, {"title", "Dentist"}, {"detail", "Bring the card"}},
        QJsonObject{{"atMs", 1799000000123.0},
                    {"title", QString(200, QChar(0x00e9))},
                    {"detail", QString(200, QLatin1Char('d'))}}};
    check(calendarUpdates.size() == 4 &&
              calendarUpdates[0] ==
                  QJsonObject{{"document", "{\"version\":2,\"events\":[]}"}, {"reminders", firstReminders}} &&
              calendarUpdates[1] == QJsonObject{{"reminders", QJsonArray{}}} &&
              calendarUpdates[2] == QJsonObject{{"document", longest}} &&
              calendarUpdates[3].value("document").toString() == QStringLiteral("lost"),
          "the host was given four calendar patches, each holding only the members that were set, and none "
          "for an empty patch or one outside the limits");
    check(fake.reminders.isEmpty(), "the empty reminders array replaced the two reminders");
    // The exact milliseconds survive the trip: JSON writes them as integers.
    check(calendarUpdates.size() == 4 &&
              calendarUpdates[0].value("reminders").toArray().at(1).toObject().value("atMs").toInteger() ==
                  1799000000123LL,
          "a reminder's atMs reaches the host to the millisecond");

    check(passed(kCalendarScan), "scanCode returns when the scanner opens and throws calendar/no-scanner after");
    check(passed(kCalendarImports),
          "takeImport drops an import, and a taken, fractional, negative or NaN id throws calendar/missing-import");
    std::vector<QJsonObject> scans;
    std::vector<QJsonObject> takes;
    for (const Call& call : fake.calls) {
      if (call.service != RNQNX_HOST_SETTINGS_CALENDAR) continue;
      if (call.command == RNQNX_HOST_SETTINGS_COMMAND_SCAN) scans.push_back(argsOf(call));
      if (call.command == RNQNX_HOST_SETTINGS_COMMAND_TAKE_IMPORT) takes.push_back(argsOf(call));
    }
    check(scans.size() == 2 && scans[0].isEmpty() && scans[1].isEmpty(),
          "each scanCode reached the host as a scan command with no arguments");
    check(takes.size() == 2 && takes[0] == QJsonObject{{"importId", 8}} && takes[1] == takes[0],
          "only the two takes of import 8 reached the host, as {\"importId\":8}");

    // A shell change, then a third event from the shell's Calendar page.
    api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_SHELL, 0);
    wait(100);
    QJsonObject& calendar = fake.state[RNQNX_HOST_SETTINGS_CALENDAR];
    QJsonArray shellEvents = calendar.value("shellEvents").toArray();
    shellEvents.append(QJsonObject{{"date", "2027-02-14"}, {"title", "Dinner"}});
    calendar.insert("shellEvents", shellEvents);
    api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CALENDAR, 0);
    check(passed(kCalendarEvent),
          "a calendar event (a = 5) reaches the calendar listener with the new snapshot, and a shell event does not");

    check(!fake.calledOffGuiThread, "every host call ran on the GUI thread");
    api.destroy(root);
  }

  // Nobody is mounted: the event has no listener left to call.
  const int readsBefore = fake.reads;
  api.host_event(RNQNX_HOST_EVENT_SETTINGS, RNQNX_HOST_SETTINGS_CELLULAR, 0);
  wait(50);
  check(fake.reads == readsBefore, "no snapshot is read for an event after the app is destroyed");

  {
    // A host built before the settings members: its table ends where they begin.
    rnqnx_embed_host older = table;
    older.struct_size = static_cast<uint32_t>(offsetof(rnqnx_embed_host, settings_read));
    check(api.set_host(&older) == 0, "a host table that ends before settings_read is accepted");
    rnqnx_embed_root* root =
        api.create(slot, RNQNX_EMBED_SETTINGS_FIXTURE_BUNDLE, "EmbedSettingsFixture", nullptr, error, sizeof error);
    check(root != nullptr, "the settings fixture mounts on the older host");
    if (root == nullptr) {
      std::printf("  create said: %s\n", error);
      return 1;
    }
    check(passed(kUnavailable) && pixel(window, squareCentre(kNitro)) == kFail && fake.reads == readsBefore,
          "on that host all five classes refuse to construct and the host is not called");
    api.destroy(root);
  }

  {
    // A host with the settings members and no calendar store: it answers
    // RNQNX_HOST_UNREACHABLE for service 5.
    fake.state.erase(RNQNX_HOST_SETTINGS_CALENDAR);
    const size_t callsBefore = fake.calls.size();
    check(api.set_host(&table) == 0, "the full host table is accepted again");
    rnqnx_embed_root* root =
        api.create(slot, RNQNX_EMBED_SETTINGS_FIXTURE_BUNDLE, "EmbedSettingsFixture", nullptr, error, sizeof error);
    check(root != nullptr, "the settings fixture mounts on a host without a calendar store");
    if (root == nullptr) {
      std::printf("  create said: %s\n", error);
      return 1;
    }
    check(passed(kNitro) && passed(kCalendarMissing),
          "on that host the four settings classes construct and CalendarStore refuses to");
    bool calendarCalled = false;
    for (size_t index = callsBefore; index < fake.calls.size(); ++index) {
      if (fake.calls[index].service == RNQNX_HOST_SETTINGS_CALENDAR) calendarCalled = true;
    }
    check(!calendarCalled, "no calendar command reaches a host without a calendar store");
    api.destroy(root);
  }

  check(api.set_host(nullptr) == 0, "the host table can be taken away");
  rnqnx_embed_unload(&api);
  std::printf("%s: %d failure(s)\n",
              g_failures == 0 ? "RNQNX_EMBED_SETTINGS_HOST_TEST_PASSED" : "RNQNX_EMBED_SETTINGS_HOST_TEST_FAILED",
              g_failures);
  return g_failures == 0 ? 0 : 1;
}
