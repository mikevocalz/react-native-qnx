// SPDX-License-Identifier: MIT
// Mounted by tests/cpp/embed/EmbedSettingsHostTest.cpp, which gives the embed
// library a fake host that shares its settings. The app calls the four Nitro
// objects the Marathon Settings app uses and the CalendarStore the Calendar
// app uses, and draws one 16x16 square per
// check: grey while it runs, green when it passed, red when it failed. The
// test reads the squares from the window's pixels.
import React from 'react';
import { AppRegistry, View } from 'react-native';
import { create } from 'zustand';

// The order is the order of the squares. The test names them by index.
const CHECKS = [
  'nitro', // 0
  'shell', // 1
  'wifi', // 2
  'bluetooth', // 3
  'cellular', // 4
  'update', // 5
  'join', // 6
  'codes', // 7
  'event', // 8
  'unavailable', // 9
  'calendar', // 10
  'calendarUpdate', // 11
  'calendarRange', // 12
  'calendarNotSaved', // 13
  'calendarEvent', // 14
  'calendarMissing', // 15
  'calendarScan', // 16
  'calendarImports', // 17
];

const CALENDAR_KEY = 'marathon.CalendarStore';
// 16 bytes of UTF-8 repeated 65536 times: exactly the 1048576 bytes a
// calendar document may hold. The test's host starts with the same text.
const LONGEST_DOCUMENT = 'xab "c" \\ caf\u00e9\n'.repeat(65536);
// The text of each of the host's four imports: also 1048576 bytes, with a
// quote, a backslash and a line break JSON escapes in every 16.
const IMPORT_TEXT = 'XSUMMARY:"a\\b"\r\n'.repeat(65536);
const IMPORTS = [
  { id: 7, origin: 'browser', name: 'dentist.ics' },
  { id: 8, origin: 'code', name: 'Caf\u00e9 "night".ics' },
  { id: 9, origin: 'browser', name: 'team.ics' },
  { id: 10, origin: 'code', name: 'gym.ics' },
];
const importsMatch = (imports, ids) =>
  imports.length === ids.length &&
  imports.every((entry, index) => {
    const expected = IMPORTS.find((candidate) => candidate.id === ids[index]);
    return (
      entry.id === expected.id &&
      entry.origin === expected.origin &&
      entry.name === expected.name &&
      entry.text === IMPORT_TEXT
    );
  });

const KEYS = [
  'marathon.ShellSettings',
  'marathon.WifiSettings',
  'marathon.BluetoothSettings',
  'marathon.CellularStatus',
];

const useFixture = create(() => ({ results: {} }));
const expect = (name, ok) =>
  useFixture.setState((s) => ({ results: { ...s.results, [name]: ok === true } }));

/** The stable code at the front of a thrown native call, after Nitro's member prefix. */
const codeOf = (error) => {
  const match = /^(?:[\w.$]+(?:\(\.\.\.\))?: )?([a-z0-9-]+\/[a-z0-9-]+)/.exec(
    String(error?.message ?? error)
  );
  return match ? match[1] : undefined;
};
const thrownCode = (call) => {
  try {
    call();
    return 'returned';
  } catch (error) {
    return codeOf(error);
  }
};

/** The object, `'missing'` when no class has that key, or `'threw'`. */
function construct(key) {
  const proxy = globalThis.NitroModulesProxy;
  if (proxy == null || !proxy.hasHybridClass(key)) return 'missing';
  try {
    const Class = proxy.getHybridClass(key);
    return new Class();
  } catch {
    return 'threw';
  }
}

function checkSnapshots(shell, wifi, bluetooth, cellular) {
  const s = shell.getSnapshot();
  expect(
    'shell',
    s.clockFormat === '12h' &&
      s.brightnessStep === 3 &&
      s.volumePercent === 40 &&
      s.isWheelReversed === false &&
      s.lockDelay === '2-minutes' &&
      s.isStoragePersistent === true &&
      // Nitro writes every member of a struct; an absent one reads undefined.
      s.batteryMillivolts === undefined
  );
  const w = wifi.getSnapshot();
  expect(
    'wifi',
    w.isRadioOn === true &&
      w.scan === 'results' &&
      w.networks.length === 2 &&
      w.networks[0].id === 0 &&
      w.networks[0].name === 'Workshop' &&
      w.networks[0].detail === '5 GHz   Secured   -61 dBm' &&
      w.networks[0].isJoinable === true &&
      w.networks[0].isSecured === true &&
      w.networks[1].id === 1 &&
      w.networks[1].name === 'Caf\u00e9 "Guest"' &&
      // Long enough that the first buffer the library offers is too small.
      w.networks[1].detail.length === 1100 &&
      w.networks[1].isSecured === false &&
      w.connectedName === undefined &&
      w.join === 'idle'
  );
  const b = bluetooth.getSnapshot();
  expect(
    'bluetooth',
    b.isRadioOn === true &&
      b.scan === 'idle' &&
      b.devices.length === 1 &&
      b.devices[0].name === 'Headphones' &&
      b.devices[0].detail === 'Public   -50 dBm'
  );
  const c = cellular.getSnapshot();
  expect(
    'cellular',
    c.isModemPresent === true &&
      c.registration === 'registered' &&
      c.signalLevel === 3 &&
      c.operatorName === 'Marathon Mobile'
  );
}

function checkCommands(shell, wifi, bluetooth) {
  // The fake saves the first update and refuses the second.
  shell.update({ volumePercent: 55, isWheelReversed: true });
  const after = shell.getSnapshot();
  expect(
    'update',
    after.volumePercent === 55 &&
      after.isWheelReversed === true &&
      after.clockFormat === '12h' &&
      thrownCode(() => shell.update({ clockFormat: '24h', lockDelay: 'never' })) ===
        'settings/not-saved' &&
      shell.getSnapshot().clockFormat === '12h'
  );
  // The test checks what the host was given.
  expect('join', thrownCode(() => wifi.join(1, 'p"a\\ss w\u00f6rd')) === 'returned');
  expect(
    'codes',
    thrownCode(() => wifi.startScan()) === 'wifi/radio-off' &&
      thrownCode(() => wifi.releaseScan()) === 'returned' &&
      thrownCode(() => wifi.cancelJoin()) === 'returned' &&
      thrownCode(() => bluetooth.startScan()) === 'bluetooth/busy' &&
      thrownCode(() => bluetooth.releaseScan()) === 'returned'
  );
}

function checkCalendarSnapshot(calendar) {
  const s = calendar.getSnapshot();
  expect(
    'calendar',
    // Longer than any first buffer the library offers.
    s.document === LONGEST_DOCUMENT &&
      s.isStoragePersistent === false &&
      s.shellEvents.length === 2 &&
      s.shellEvents[0].date === '2027-01-04' &&
      s.shellEvents[0].title === 'Dentist' &&
      s.shellEvents[1].date === '2027-01-09' &&
      s.shellEvents[1].title === 'Caf\u00e9 "night"' &&
      // With the document, about 7 MB of escaped JSON.
      importsMatch(s.imports, [7, 8, 9, 10]) &&
      s.canScanCodes === true
  );
}

function checkCalendarImports(calendar) {
  // The fake opens its scanner once, then reports it gone.
  expect(
    'calendarScan',
    thrownCode(() => calendar.scanCode()) === 'returned' &&
      thrownCode(() => calendar.scanCode()) === 'calendar/no-scanner'
  );
  const take = (id) => thrownCode(() => calendar.takeImport(id));
  const taken = take(8) === 'returned';
  expect(
    'calendarImports',
    taken &&
      importsMatch(calendar.getSnapshot().imports, [7, 9, 10]) &&
      take(8) === 'calendar/missing-import' &&
      // None of these reaches the host.
      take(1.5) === 'calendar/missing-import' &&
      take(-1) === 'calendar/missing-import' &&
      take(Number.NaN) === 'calendar/missing-import'
  );
}

function checkCalendarCommands(calendar) {
  // The test checks what the host was given for each saved patch.
  calendar.update({
    document: '{"version":2,"events":[]}',
    reminders: [
      { atMs: 1798794000000, title: 'Dentist', detail: 'Bring the card' },
      { atMs: 1799000000123, title: '\u00e9'.repeat(200), detail: 'd'.repeat(200) },
    ],
  });
  const saved = calendar.getSnapshot().document === '{"version":2,"events":[]}';
  calendar.update({ reminders: [] });
  calendar.update({ document: LONGEST_DOCUMENT });
  // Nothing to save: the host is not called.
  calendar.update({});
  expect('calendarUpdate', saved && calendar.getSnapshot().document === LONGEST_DOCUMENT);

  // None of these reaches the host.
  const reminder = { atMs: 1798794000000, title: 'Dentist', detail: '' };
  const outOfRange = (patch) =>
    thrownCode(() => calendar.update(patch)) === 'settings/out-of-range';
  expect(
    'calendarRange',
    outOfRange({ reminders: Array.from({ length: 65 }, () => reminder) }) &&
      outOfRange({ reminders: [{ ...reminder, title: 't'.repeat(201) }] }) &&
      outOfRange({ reminders: [{ ...reminder, detail: 'd'.repeat(201) }] }) &&
      outOfRange({ reminders: [{ ...reminder, atMs: Number.NaN }] }) &&
      outOfRange({ reminders: [{ ...reminder, atMs: Number.POSITIVE_INFINITY }] }) &&
      outOfRange({ document: LONGEST_DOCUMENT + 'x' }) &&
      // A good document does not go without its bad reminders.
      outOfRange({ document: 'kept back', reminders: [{ ...reminder, atMs: Number.NaN }] }) &&
      calendar.getSnapshot().document === LONGEST_DOCUMENT
  );

  // The fake refuses its fourth calendar update.
  expect(
    'calendarNotSaved',
    thrownCode(() => calendar.update({ document: 'lost', reminders: [reminder] })) ===
      'settings/not-saved' && calendar.getSnapshot().document === LONGEST_DOCUMENT
  );
}

function listenToCalendar(calendar) {
  // Three saved updates and one taken import each report a calendar change,
  // then the test reports a shell change and a third shell event. The shell
  // change must not reach this listener.
  let calls = 0;
  calendar.addOnChangedListener((snapshot) => {
    calls += 1;
    if (snapshot.shellEvents.length === 3)
      expect(
        'calendarEvent',
        calls === 5 &&
          snapshot.document === LONGEST_DOCUMENT &&
          importsMatch(snapshot.imports, [7, 9, 10]) &&
          snapshot.shellEvents[2].date === '2027-02-14' &&
          snapshot.shellEvents[2].title === 'Dinner'
      );
  });
}

function listenToCellular(cellular) {
  // The test reports signal level 4, then a Wi-Fi change, then level 2 with
  // a SIM that asks for its PIN. The
  // first listener removes itself on its first call and must not hear the
  // rest; the second hears the two cellular changes and nothing else.
  let removedCalls = 0;
  const levels = [];
  const subscription = cellular.addOnChangedListener(() => {
    removedCalls += 1;
    subscription.remove();
    subscription.remove();
  });
  cellular.addOnChangedListener((snapshot) => {
    levels.push(snapshot.signalLevel);
    if (snapshot.signalLevel === 2)
      expect(
        'event',
        removedCalls === 1 && levels.join(',') === '4,2' && snapshot.registration === 'sim-locked'
      );
  });
}

function run() {
  const objects = KEYS.map(construct);
  const calendar = construct(CALENDAR_KEY);
  if (objects.every((object) => object === 'threw')) {
    // The host's table ends before its settings: every class is registered
    // and none can be built, which the apps report as a missing object.
    expect('nitro', false);
    expect('unavailable', calendar === 'threw');
    return;
  }
  if (calendar === 'threw') {
    // A host with settings and no calendar store: the class is registered
    // and refuses to construct.
    expect('calendarMissing', true);
  } else if (typeof calendar !== 'object') {
    expect('calendarMissing', false);
    expect('calendar', false);
  }
  const all = objects.every((object) => typeof object === 'object');
  expect('nitro', all);
  if (!all) return;
  const [shell, wifi, bluetooth, cellular] = objects;
  const guarded = (names, work) => {
    try {
      work();
    } catch {
      names.forEach((name) => expect(name, false));
    }
  };
  listenToCellular(cellular);
  guarded(['shell', 'wifi', 'bluetooth', 'cellular'], () =>
    checkSnapshots(shell, wifi, bluetooth, cellular)
  );
  guarded(['update', 'join', 'codes'], () => checkCommands(shell, wifi, bluetooth));
  if (typeof calendar !== 'object') return;
  listenToCalendar(calendar);
  guarded(['calendar'], () => checkCalendarSnapshot(calendar));
  guarded(['calendarUpdate', 'calendarRange', 'calendarNotSaved'], () =>
    checkCalendarCommands(calendar)
  );
  guarded(['calendarScan', 'calendarImports'], () => checkCalendarImports(calendar));
}

const COLORS = { undefined: '#808080', true: '#00ff00', false: '#ff0000' };

function EmbedSettingsFixture() {
  const results = useFixture((state) => state.results);
  return (
    <View style={{ flex: 1, backgroundColor: '#ffffff' }}>
      {CHECKS.map((name, index) => (
        <View
          key={name}
          style={{
            position: 'absolute',
            left: 4 + index * 20,
            top: 4,
            width: 16,
            height: 16,
            backgroundColor: COLORS[String(results[name])],
          }}
        />
      ))}
    </View>
  );
}

AppRegistry.registerComponent('EmbedSettingsFixture', () => EmbedSettingsFixture);
run();
