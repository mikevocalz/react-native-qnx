// Render through the public QNX entry and Qt Quick. A nonzero layout plus a
// captured frame checks mounting. Press and scroll behavior need input tests.
import React from 'react';
import {
  AppRegistry,
  Text,
  TouchableHighlight,
  TouchableWithoutFeedback,
  View,
  VirtualizedSectionList,
} from 'react-native';

const sections = [
  { key: 'Fruit', data: ['Pear', 'Cherry'] },
  { key: 'Herbs', data: ['Basil', 'Mint'] },
];

function measured(name) {
  return ({ nativeEvent: { layout } }) => {
    const { width, height } = layout;
    if (width > 0 && height > 0) console.log(`RNQNX_HOST_LAYOUT ${name} ${width}x${height}`);
  };
}

const label = { fontSize: 18, color: '#fff' };
const button = { padding: 14, marginBottom: 10, borderRadius: 8, backgroundColor: '#196966' };

function Probe() {
  return (
    <View style={{ flex: 1, backgroundColor: '#102033', padding: 20 }}>
      <TouchableHighlight
        style={button}
        onLayout={measured('TouchableHighlight')}
        onPress={() => console.log('RNQNX_HOST_PRESS highlight')}
        underlayColor="#325795"
      >
        <Text style={label}>TouchableHighlight</Text>
      </TouchableHighlight>
      <TouchableWithoutFeedback
        onLayout={measured('TouchableWithoutFeedback')}
        onPress={() => console.log('RNQNX_HOST_PRESS without-feedback')}
      >
        <View style={button}>
          <Text style={label}>TouchableWithoutFeedback</Text>
        </View>
      </TouchableWithoutFeedback>
      <VirtualizedSectionList
        sections={sections}
        getItemCount={(data) => data.length}
        getItem={(data, index) => data[index]}
        keyExtractor={(item) => item}
        renderSectionHeader={({ section }) => (
          <View onLayout={measured(section.key)} style={{ padding: 8, backgroundColor: '#314b72' }}>
            <Text style={label}>{section.key}</Text>
          </View>
        )}
        renderItem={({ item }) => (
          <View onLayout={measured(item)} style={{ padding: 6 }}>
            <Text style={label}>{item}</Text>
          </View>
        )}
      />
    </View>
  );
}

AppRegistry.registerComponent('RNQnxPlayground', () => Probe);
