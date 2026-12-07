// The host drives the blue control through the real Qt gesture handler.
// The controlled Router drawer uses RN Animated; the control's movement uses
// Reanimated so both scheduling paths participate in the same settle/wake run.
const React = require('react');
const { AppRegistry, View, findNodeHandle } = require('react-native');
const {
  GestureDetector,
  GestureHandlerRootView,
  useTapGesture,
} = require('react-native-gesture-handler');
const Animated = require('react-native-reanimated').default;
const { useAnimatedStyle, useSharedValue, withTiming } = require('react-native-reanimated');
const { scheduleOnRN, scheduleOnUI } = require('react-native-worklets');
const { JsDrawer } = require('../../packages/expo-router-qnx/src/JsDrawer');

const h = React.createElement;
const proof = globalThis.__rnqnxIntegration;

function IdleDrawer() {
  const [open, setOpen] = React.useState(false);
  const offset = useSharedValue(0);
  const marker = React.useRef(null);
  const markerStyle = useAnimatedStyle(() => ({ transform: [{ translateX: offset.value }] }));
  const toggle = () => setOpen((previous) => !previous);
  const tap = useTapGesture({
    onDeactivate: () => {
      'worklet';
      scheduleOnRN(toggle);
    },
  });
  React.useEffect(() => {
    offset.value = withTiming(open ? 40 : 0, { duration: 100 });
    proof.markerTag = findNodeHandle(marker.current);
  }, [open, offset]);
  React.useEffect(() => {
    function markDrained() {
      proof.drawerMicrotaskDrained = true;
    }
    globalThis.__rnqnxIdleMicrotask = () =>
      scheduleOnUI(() => {
        'worklet';
        queueMicrotask(() => scheduleOnRN(markDrained));
      });
    return () => {
      delete globalThis.__rnqnxIdleMicrotask;
    };
  }, []);
  return h(
    GestureHandlerRootView,
    { style: { flex: 1 } },
    h(
      View,
      { style: { flex: 1, backgroundColor: 'white' } },
      h(
        JsDrawer,
        {
          open,
          onOpen: () => setOpen(true),
          onClose: () => setOpen(false),
          onTransitionEnd: (closing) => {
            proof.drawerState = closing ? 'closed' : 'open';
          },
          layout: { width: 240, height: 180 },
          drawerWidth: 100,
          drawerStyle: { backgroundColor: '#ff0000' },
          renderDrawerContent: () => h(View, { style: { flex: 1, backgroundColor: '#ff0000' } }),
        },
        h(View, { style: { flex: 1, backgroundColor: 'white' } })
      ),
      h(
        GestureDetector,
        { gesture: tap },
        h(Animated.View, {
          ref: marker,
          collapsable: false,
          style: [
            {
              position: 'absolute',
              left: 120,
              top: 10,
              width: 30,
              height: 30,
              backgroundColor: '#0000ff',
            },
            markerStyle,
          ],
        })
      )
    )
  );
}
AppRegistry.registerComponent('RnqnxIdleDrawer', () => IdleDrawer);
