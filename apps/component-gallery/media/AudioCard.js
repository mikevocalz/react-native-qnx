const React = require('react');
const { View, Text, Pressable } = require('react-native');
const { QtVideo } = require('../../../packages/react-native-qnx/qt');
const { INK, MUTED, ACCENT, PANEL, SELECTED, DANGER } = require('./theme.js');
const { BUNDLED_TONE } = require('./sources.js');

const { createStore } = require('zustand/vanilla');
const { useStore } = require('zustand');

const h = React.createElement;

function Button({ title, onPress }) {
  return h(
    Pressable,
    {
      onPress,
      accessibilityRole: 'button',
      accessibilityLabel: title,
      style: ({ pressed }) => ({
        minHeight: 40,
        paddingHorizontal: 18,
        justifyContent: 'center',
        borderRadius: 9,
        marginRight: 8,
        backgroundColor: pressed ? '#237a80' : SELECTED,
      }),
    },
    h(Text, { style: { color: '#f2ffff', fontSize: 15 } }, title)
  );
}

/**
 * Audio card: play/pause and volume buttons around a zero-size QtVideo that
 * plays the bundled tone. There is no separate audio component; QtVideo with
 * an audio-only file decodes and plays through the same Qt AudioOutput.
 */
function AudioCard({ width, bare = false }) {
  const store = React.useMemo(
    () => createStore(() => ({ paused: true, volume: 0.5, status: 'idle', output: '' })),
    []
  );
  const { paused, volume, status, output } = useStore(store, (state) => state);
  const changeVolume = (by) =>
    store.setState((state) => ({
      volume: Math.max(0, Math.min(1, +(state.volume + by).toFixed(1))),
    }));
  const ref = React.useRef(null);
  return h(
    View,
    {
      style: bare
        ? { width: '100%' }
        : { width, backgroundColor: PANEL, borderRadius: 14, padding: 16, marginBottom: 20 },
    },
    !bare && h(Text, { style: { color: INK, fontSize: 17, marginBottom: 4 } }, 'Audio'),
    !bare &&
      h(
        Text,
        { style: { color: MUTED, fontSize: 13, marginBottom: 10 } },
        'Qt AudioOutput through io-snd; plays a bundled 3 s tone'
      ),
    h(QtVideo, {
      ref,
      source: BUNDLED_TONE,
      paused,
      volume,
      repeat: false,
      style: { width: 1, height: 1 },
      onLoad: ({ duration, audioDevice }) =>
        store.setState({
          output: audioDevice || 'No audio output',
          status: `loaded, ${duration.toFixed(1)} s`,
        }),
      onProgress: ({ currentTime }) => {
        if (!store.getState().paused)
          store.setState({ status: `playing ${currentTime.toFixed(1)} s` });
      },
      onEnd: () => store.setState({ status: 'ended', paused: true }),
      onError: ({ message }) => store.setState({ status: `error: ${message}`, paused: true }),
    }),
    h(
      View,
      { style: { flexDirection: 'row', marginBottom: 8 } },
      h(Button, {
        title: paused ? 'Play' : 'Pause',
        onPress: () => {
          if (paused && status === 'ended') ref.current?.seek(0);
          store.setState({ paused: !paused, status: paused ? 'starting' : 'paused' });
        },
      }),
      h(Button, {
        title: 'Volume -',
        onPress: () => changeVolume(-0.1),
      }),
      h(Button, {
        title: 'Volume +',
        onPress: () => changeVolume(0.1),
      })
    ),
    h(
      Text,
      {
        style: { color: status.startsWith('error') ? DANGER : ACCENT, fontSize: 13 },
        accessibilityLabel: 'Audio status',
      },
      `${status}  ·  volume ${Math.round(volume * 100)}%${output ? '  ·  ' + output : ''}`
    )
  );
}

module.exports = { AudioCard };
