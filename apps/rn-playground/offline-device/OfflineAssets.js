import React from 'react';
import { AppRegistry, Image, Text, View } from 'react-native';

const image = require('./offline-marker.png');
// The deployment stages the registered file in assets/fonts beside the host.
const font = require('./fonts/RunnerProofFace.ttf');

function OfflineAssets() {
  if (!Image.resolveAssetSource(font).uri.startsWith('file:')) {
    throw new Error('Expected the font asset to resolve from a local bundle');
  }
  return (
    <View style={{ flex: 1, backgroundColor: '#000000' }}>
      <Image source={image} style={{ width: 36, height: 36 }} />
      <Text
        style={{
          width: 430,
          height: 74,
          fontSize: 42,
          fontFamily: 'RunnerProofFace',
          color: '#00ff00',
        }}
      >
        iiiiiiiiii
      </Text>
    </View>
  );
}

AppRegistry.registerComponent('RNQnxPlayground', () => OfflineAssets);
