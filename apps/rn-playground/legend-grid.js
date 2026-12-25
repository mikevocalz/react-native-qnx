// SPDX-License-Identifier: MIT
// @legendapp/list 4.0.0-next.9 over 10,000 items, for
// tests/native/legend-list/LegendGridHostTest.cpp. Each cell paints a colour
// that encodes its index (red = index % 256, green = floor(index / 256),
// blue = 200; headers use blue = 100), so the native test can read from pixels
// which item sits where after a scroll. No state hooks: the variant is chosen
// by component name and the list is driven through its ref.
const React = require('react');
const { AppRegistry, View } = require('react-native');
const { LegendList } = require('@legendapp/list/react-native');

const COUNT = 10000;
const ROW = 60;
const STICKY_EVERY = 500;
const h = React.createElement;
const data = Array.from({ length: COUNT }, (_, index) => index);
const stickyHeaderIndices = data.filter((index) => index % STICKY_EVERY === 0);

const probe = {
  ref: React.createRef(),
  logs: [],
  rejections: [],
  renders: 0,
};
globalThis.__rnqnxLegendGrid = probe;

// Anything LegendList or React logs is a failure for this check.
for (const level of ['warn', 'error']) {
  const original = console[level];
  console[level] = (...args) => {
    probe.logs.push(level + ': ' + args.map(String).join(' '));
    if (original) original.apply(console, args);
  };
}
if (globalThis.HermesInternal?.enablePromiseRejectionTracker) {
  globalThis.HermesInternal.enablePromiseRejectionTracker({
    allRejections: true,
    onUnhandled: (_id, error) => probe.rejections.push(String(error && (error.stack || error))),
  });
}

// The test calls these through runtime evaluation; a rejected scroll promise
// is recorded rather than lost.
probe.scrollToIndex = (index) =>
  probe.ref.current
    .scrollToIndex({ index, animated: false })
    .catch((error) => probe.rejections.push(String(error)));
probe.scrollToOffset = (offset) =>
  probe.ref.current
    .scrollToOffset({ offset, animated: false })
    .catch((error) => probe.rejections.push(String(error)));

function colour(index, header) {
  const red = index % 256;
  const green = Math.floor(index / 256);
  return 'rgb(' + red + ',' + green + ',' + (header ? 100 : 200) + ')';
}

function renderItem({ item }) {
  probe.renders += 1;
  const header = probe.sticky && item % STICKY_EVERY === 0;
  return h(View, { style: { height: ROW, backgroundColor: colour(item, header) } });
}

function grid(numColumns, sticky) {
  return function LegendGrid() {
    probe.sticky = sticky;
    probe.numColumns = numColumns;
    return h(
      View,
      { style: { flex: 1, backgroundColor: '#000000' } },
      h(LegendList, {
        ref: probe.ref,
        style: { flex: 1 },
        data,
        numColumns,
        recycleItems: true,
        estimatedItemSize: ROW,
        keyExtractor: (item) => String(item),
        renderItem,
        stickyHeaderIndices: sticky ? stickyHeaderIndices : undefined,
      })
    );
  };
}

AppRegistry.registerComponent('LegendGrid2', () => grid(2, false));
AppRegistry.registerComponent('LegendGrid4', () => grid(4, false));
AppRegistry.registerComponent('LegendGridSticky', () => grid(1, true));
