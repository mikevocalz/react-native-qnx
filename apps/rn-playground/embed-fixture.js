// Mounted by tests/native/embed/EmbedHostTest.cpp into a Qt Quick item that
// covers part of a host window. Each press toggles the root between red and
// yellow, so the test can tell from pixels whether a press reached JavaScript.
// The magenta square sits outside the root's rectangle and must never be
// drawn or pressable; the black square marks the root's bottom-right corner.
import React from 'react';
import { AppRegistry, BackHandler, Text, View } from 'react-native';
import { create } from 'zustand';

const useTaps = create(() => ({ taps: 0 }));
const recordTap = () => useTaps.setState((state) => ({ taps: state.taps + 1 }));

// Back undoes a press: handled while the root is yellow, unhandled once red.
BackHandler.addEventListener('hardwareBackPress', () => {
  if (useTaps.getState().taps % 2 === 0) return false;
  recordTap();
  return true;
});

function EmbedFixture({ label }) {
  const taps = useTaps((state) => state.taps);
  return (
    <View
      style={{ flex: 1, backgroundColor: taps % 2 === 0 ? '#ff0000' : '#ffff00' }}
      onTouchStart={recordTap}
    >
      <View
        style={{
          position: 'absolute',
          left: -60,
          top: -60,
          width: 40,
          height: 40,
          backgroundColor: '#ff00ff',
        }}
      />
      <View
        style={{
          position: 'absolute',
          right: 0,
          bottom: 0,
          width: 20,
          height: 20,
          backgroundColor: '#000000',
        }}
      />
      <Text style={{ marginTop: 40, marginLeft: 20 }}>
        {label} {taps}
      </Text>
    </View>
  );
}

AppRegistry.registerComponent('EmbedFixture', () => EmbedFixture);
