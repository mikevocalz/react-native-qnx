// SPDX-License-Identifier: MIT
// Mounted by tests/cpp/embed/EmbedSettingsHostTest.cpp, which gives the embed
// library a fake host that shares its settings. The app calls the four Nitro
// objects the Marathon Settings app uses and draws one 16x16 square per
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
];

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
  if (objects.every((object) => object === 'threw')) {
    // The host's table ends before its settings: every class is registered
    // and none can be built, which the apps report as a missing object.
    expect('nitro', false);
    expect('unavailable', true);
    return;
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
