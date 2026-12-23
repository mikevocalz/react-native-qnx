import 'react-native-reanimated';
import React from 'react';
import { AppRegistry, TurboModuleRegistry } from 'react-native';
import { requireGpuBindings } from './interop.mjs';

export function registerProbe(animate) {
  AppRegistry.registerComponent('RNQnxPlayground', () => {
    // Both packages look up their installers during module evaluation.
    requireGpuBindings(TurboModuleRegistry);
    const SnapshotProbe = require('./SnapshotProbe.native').default;
    return function Probe() {
      return <SnapshotProbe animate={animate} />;
    };
  });
}
