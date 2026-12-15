// @ts-nocheck: React test renderer with a native component stand-in.
import assert from 'node:assert/strict';
import Module, { createRequire } from 'node:module';
const require = createRequire(import.meta.url);
const React = require('react');
const { act, create } = require('react-test-renderer');
const playerPath = require.resolve('../../packages/react-native-qnx/video/index.js');
const oldModule = require.cache[playerPath];
const originalLoad = Module._load;
const oldAct = globalThis.IS_REACT_ACT_ENVIRONMENT;
let renderer;
try {
  globalThis.IS_REACT_ACT_ENVIRONMENT = true;
  delete require.cache[playerPath];
  Module._load = function (name, parent, isMain) {
    if (name === '../qt' && parent.filename === playerPath) return { QtVideo: 'QtVideo' };
    return originalLoad.call(this, name, parent, isMain);
  };
  const { VideoPlayer, VideoView } = require(playerPath);
  Module._load = originalLoad;
  const player = new VideoPlayer('first.mp4');
  const ref = React.createRef();
  const changes = [];
  const states = [];
  player.addEventListener('onPlaybackStateChange', (event) => states.push(event.isPlaying));
  act(() => {
    renderer = create(
      React.createElement(VideoView, { player, ref, onFullscreenChange: (v) => changes.push(v) })
    );
  });
  const view = () => renderer.root.findByType('QtVideo').props;
  const original = view();
  act(() => player.play());
  assert.equal(player.isPlaying, false);
  assert.deepEqual(states, []);
  act(() => original.onLoad({ duration: 8, width: 480, height: 270 }));
  assert.equal(player.isPlaying, true);
  assert.deepEqual(states, [true]);
  act(() => view().onProgress({ currentTime: 2, playableDuration: 7 }));
  assert.equal(player.bufferedPosition, 7);
  act(() => ref.current.enterFullscreen());
  assert.equal(view().fullscreen, true);
  act(() => view().onFullscreen({ fullscreen: false }));
  assert.equal(view().fullscreen, false);
  assert.deepEqual(changes, [true, false]);
  await act(async () => player.replaceSourceAsync('next.mp4'));
  assert.equal(player.currentTime, 0);
  assert.equal(player.bufferedPosition, 0);
  act(() => original.onError({ code: 1, message: 'late error' }));
  assert.equal(player.status, 'loading');
  const next = view();
  act(() => next.onLoad({ duration: 4, width: 480, height: 270 }));
  act(() => next.onEnd());
  assert.equal(player.isPlaying, false);
  assert.equal(states.at(-1), false);
  act(() => player.play());
  act(() => player.release());
  assert.equal(renderer.toJSON(), null);
  assert.equal(player.isPlaying, false);
  assert.equal(player.source, null);
  act(() => next.onLoad({ duration: 10 }));
  await player.replaceSourceAsync('ignored.mp4');
  assert.equal(player.status, 'idle');
  assert.equal(player.source, null);
  console.log('Qt video component playback, fullscreen, replacement and release passed');
} finally {
  if (renderer) act(() => renderer.unmount());
  globalThis.IS_REACT_ACT_ENVIRONMENT = oldAct;
  Module._load = originalLoad;
  if (oldModule) require.cache[playerPath] = oldModule;
  else delete require.cache[playerPath];
}
