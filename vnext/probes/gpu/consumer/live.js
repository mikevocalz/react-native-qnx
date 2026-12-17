import 'react-native-reanimated';
import React from 'react';
import { AppRegistry } from 'react-native';
import SnapshotProbe from './SnapshotProbe.native';

function Sequence() {
  return <SnapshotProbe animate />;
}

AppRegistry.registerComponent('RNQnxPlayground', () => Sequence);
