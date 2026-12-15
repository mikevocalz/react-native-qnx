'use strict';
// A JavaScript implementation of the react-native-video 7 player API on top of
// QtVideo (Qt Multimedia). It is not the upstream package: 7.0.0-beta.12 needs
// Nitro v0 (`NitroModules.createHybridObject`, nitrogen 0.35 C++), which the
// pinned Nitro v1 runtime on QNX does not provide. Metro aliases
// `react-native-video` to this file so `useVideoPlayer` and `VideoView` code
// runs unchanged for the subset listed in docs/component-support.md.
const React = require('react');
const { createStore } = require('zustand/vanilla');
const { useStore } = require('zustand');
const { useShallow } = require('zustand/react/shallow');
const { QtVideo } = require('../qt');

const STATUSES = ['idle', 'loading', 'readyToPlay', 'error'];

class VideoPlayer {
  constructor(source) {
    this._source = typeof source === 'string' ? { uri: source } : source || null;
    this._listeners = new Map();
    this._seekers = new Set();
    this._store = createStore(() => ({
      paused: true,
      muted: false,
      volume: 1,
      rate: 1,
      loop: false,
      currentTime: 0,
      duration: NaN,
      status: this._source ? 'loading' : 'idle',
      bufferedPosition: 0,
      released: false,
      revision: 0,
    }));
  }
  get _state() {
    return this._store.getState();
  }
  _emit(name, payload) {
    if (this._state.released) return;
    const set = this._listeners.get(name);
    if (set) for (const cb of [...set]) cb(payload);
  }
  _set(patch) {
    if (!this._state.released) this._store.setState(patch);
  }
  addEventListener(name, callback) {
    if (this._state.released) return { remove() {} };
    if (!this._listeners.has(name)) this._listeners.set(name, new Set());
    this._listeners.get(name).add(callback);
    return { remove: () => this._listeners.get(name)?.delete(callback) };
  }
  clearAllEvents() {
    this._listeners.clear();
  }
  get source() {
    return this._source;
  }
  get status() {
    return this._state.status;
  }
  get isPlaying() {
    return !this._state.paused && this._state.status === 'readyToPlay';
  }
  get duration() {
    return this._state.duration;
  }
  get currentTime() {
    return this._state.currentTime;
  }
  set currentTime(seconds) {
    this.seekTo(seconds);
  }
  get bufferedPosition() {
    return this._state.bufferedPosition;
  }
  get volume() {
    return this._state.volume;
  }
  set volume(v) {
    this._set({ volume: Math.max(0, Math.min(1, v)) });
    this._emit('onVolumeChange', { volume: this._state.volume, muted: this._state.muted });
  }
  get muted() {
    return this._state.muted;
  }
  set muted(v) {
    this._set({ muted: !!v });
    this._emit('onVolumeChange', { volume: this._state.volume, muted: this._state.muted });
  }
  get loop() {
    return this._state.loop;
  }
  set loop(v) {
    this._set({ loop: !!v });
  }
  get rate() {
    return this._state.rate;
  }
  set rate(v) {
    this._set({ rate: v });
    this._emit('onPlaybackRateChange', { rate: v });
  }
  play() {
    this._set({ paused: false });
    if (this.isPlaying)
      this._emit('onPlaybackStateChange', { isPlaying: true, isBuffering: false });
  }
  pause() {
    this._set({ paused: true });
    this._emit('onPlaybackStateChange', { isPlaying: false, isBuffering: false });
  }
  seekTo(seconds) {
    if (!Number.isFinite(seconds) || this._state.released) return;
    for (const view of this._seekers) view(Math.max(0, seconds));
  }
  seekBy(delta) {
    this.seekTo(Math.max(0, this._state.currentTime + delta));
  }
  async replaceSourceAsync(source) {
    if (this._state.released) return;
    this._source = typeof source === 'string' ? { uri: source } : source;
    this._set({
      status: source ? 'loading' : 'idle',
      currentTime: 0,
      bufferedPosition: 0,
      duration: NaN,
      revision: this._state.revision + 1,
    });
    this._emit('onStatusChange', this.status);
  }
  async initialize() {}
  async preload() {}
  release() {
    if (this._state.released) return;
    this._source = null;
    this._seekers.clear();
    this.clearAllEvents();
    this._set({
      released: true,
      paused: true,
      status: 'idle',
      currentTime: 0,
      bufferedPosition: 0,
      duration: NaN,
    });
  }
}

function useVideoPlayer(source, setup) {
  const key = typeof source === 'string' ? source : source?.uri;
  const player = React.useMemo(() => {
    const created = new VideoPlayer(source);
    if (setup) setup(created);
    return created;
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [key]);
  // Strict Mode replays the effect before the cleanup microtask. A real
  // unmount or source change still releases the previous player.
  React.useEffect(() => {
    const owner = {};
    player._owner = owner;
    return () =>
      queueMicrotask(() => {
        if (player._owner === owner) player.release();
      });
  }, [player]);
  return player;
}

function useEvent(player, name, callback) {
  const ref = React.useRef(callback);
  ref.current = callback;
  React.useEffect(() => {
    const sub = player.addEventListener(name, (payload) => ref.current?.(payload));
    return () => sub.remove();
  }, [player, name]);
}

const VideoView = React.forwardRef(function VideoView(props, ref) {
  const {
    player,
    resizeMode,
    controls,
    style,
    onFullscreenChange,
    onPictureInPictureChange,
    ...rest
  } = props;
  // A time update belongs to the subscribers to onProgress, not to the
  // native view props. Keep playback from rendering a React tree every tick.
  const s = useStore(
    player._store,
    useShallow(({ paused, muted, volume, rate, loop, released, revision }) => ({
      paused,
      muted,
      volume,
      rate,
      loop,
      released,
      revision,
    }))
  );
  const display = React.useMemo(() => createStore(() => ({ fullscreen: false })), [player]);
  const fullscreen = useStore(display, (state) => state.fullscreen);
  const changeFullscreen = React.useCallback(
    (value) => {
      display.setState({ fullscreen: value });
      onFullscreenChange?.(value);
    },
    [display, onFullscreenChange]
  );
  const native = React.useRef(null);
  React.useEffect(() => {
    if (s.released) return;
    const seek = (seconds) => native.current?.seek(seconds);
    player._seekers.add(seek);
    return () => {
      player._seekers.delete(seek);
    };
  }, [player, s.released]);
  React.useImperativeHandle(
    ref,
    () => ({
      enterFullscreen: () => changeFullscreen(true),
      exitFullscreen: () => changeFullscreen(false),
      enterPictureInPicture: () => {},
      exitPictureInPicture: () => {},
    }),
    [changeFullscreen]
  );
  if (s.released) return null;
  const current = () => !player._state.released && player._state.revision === s.revision;
  return React.createElement(QtVideo, {
    ...rest,
    key: s.revision,
    fullscreen,
    ref: native,
    style,
    source: player.source,
    paused: s.paused,
    muted: s.muted,
    volume: s.volume,
    rate: s.rate,
    repeat: s.loop,
    controls: !!controls,
    resizeMode: resizeMode === 'none' ? 'contain' : resizeMode,
    onLoad: (e) => {
      if (!current()) return;
      player._set({ status: 'readyToPlay', duration: e.duration });
      player._emit('onLoad', { duration: e.duration, width: e.width, height: e.height });
      player._emit('onStatusChange', 'readyToPlay');
      player._emit('onReadyToDisplay', undefined);
      if (player.isPlaying)
        player._emit('onPlaybackStateChange', { isPlaying: true, isBuffering: false });
    },
    onProgress: (e) => {
      if (!current()) return;
      player._set({ currentTime: e.currentTime, bufferedPosition: e.playableDuration });
      player._emit('onProgress', {
        currentTime: e.currentTime,
        bufferDuration: e.playableDuration,
      });
    },
    onEnd: () => {
      if (!current()) return;
      player._set({ paused: true });
      player._emit('onPlaybackStateChange', { isPlaying: false, isBuffering: false });
      player._emit('onEnd', undefined);
    },
    onError: (e) => {
      if (!current()) return;
      player._set({ status: 'error' });
      player._emit('onError', { code: String(e.code), message: e.message });
      player._emit('onStatusChange', 'error');
    },
    onBuffer: (e) => current() && player._emit('onBuffer', e.isBuffering),
    onSeek: (e) => {
      if (!current()) return;
      player._set({ currentTime: e.currentTime });
      player._emit('onSeek', e.currentTime);
    },
    onFullscreen: (e) => current() && changeFullscreen(e.fullscreen),
  });
});

function setAudioSessionManagementDisabled() {}

module.exports = {
  VideoPlayer,
  VideoView,
  useVideoPlayer,
  useEvent,
  setAudioSessionManagementDisabled,
  STATUSES,
};
