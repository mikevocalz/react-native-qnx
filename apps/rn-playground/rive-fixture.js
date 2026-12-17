const React = require('react');
const { AppRegistry } = require('react-native/Libraries/ReactNative/AppRegistry');
const View = require('react-native/Libraries/Components/View/View').default;
const { RiveView } = require('../../packages/react-native-qnx/qt');

function RiveFixture() {
  return (
    <View
      style={{
        flex: 1,
        backgroundColor: '#182231',
        alignItems: 'center',
        justifyContent: 'center',
      }}
    >
      <RiveView
        source="ball_test.riv"
        artboard="Artboard"
        stateMachine="State Machine 1"
        style={{ width: '90%', height: '90%' }}
        onReady={({ scene }) => console.log('RNQNX_RIVE_READY', scene)}
        onError={({ message }) => console.error('RNQNX_RIVE_ERROR', message)}
      />
    </View>
  );
}

AppRegistry.registerComponent('RNQnxPlayground', () => RiveFixture);
