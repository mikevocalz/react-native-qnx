// SPDX-License-Identifier: MIT
// Mounted by tests/cpp/embed/EmbedMediaHostTest.cpp, which gives the embed
// library a fake host table (two photos, a camera) before mounting. The app
// calls the five Nitro objects the Marathon Photos and Camera apps use and
// draws one 16x16 square per check: grey while it runs, green when it passed,
// red when it failed. The test reads the squares, and the two images, from
// the window's pixels.
import React from 'react';
import { AppRegistry, Image, View } from 'react-native';
import * as NativeComponentRegistry from 'react-native/Libraries/NativeComponent/NativeComponentRegistry';
import { create } from 'zustand';

// The order is the order of the squares, ten to a row. The test names them
// by index.
const CHECKS = [
  'nitro', // 0
  'libraryList', // 1
  'libraryTrash', // 2
  'libraryErase', // 3
  'libraryCapability', // 4
  'editorOpen', // 5
  'editorPreview', // 6
  'editorExport', // 7
  'input', // 8
  'r1Status', // 9
  'cameraCapture', // 10
  'cameraCaptureFailed', // 11
  'cameraStop', // 12
  'albums', // 13
];

// The host's live viewfinder. The test's fake host fills it with cyan.
const CameraPreview = NativeComponentRegistry.get('MarathonCameraPreview', () => ({
  uiViewClassName: 'MarathonCameraPreview',
  validAttributes: {},
}));

const useFixture = create(() => ({ results: {}, assetUri: undefined, previewUri: undefined }));
const pass = (name) => useFixture.setState((s) => ({ results: { ...s.results, [name]: true } }));
const fail = (name) => useFixture.setState((s) => ({ results: { ...s.results, [name]: false } }));
const expect = (name, ok) => (ok ? pass(name) : fail(name));

/** The stable code at the front of a rejected native call, after Nitro's member prefix. */
const codeOf = (error) => {
  const match = /^(?:[\w.$]+(?:\(\.\.\.\))?: )?([a-z0-9-]+\/[a-z0-9-]+)/.exec(
    String(error?.message ?? error)
  );
  return match ? match[1] : undefined;
};
const rejectionCode = (promise) =>
  promise.then(
    () => 'resolved',
    (error) => codeOf(error)
  );

const NEUTRAL = {
  rotationQuarterTurns: 0,
  flipped: false,
  exposure: 0,
  contrast: 0,
  warmth: 0,
  filter: 'none',
};
const QUERY = { kinds: ['photo'], onlyFavorites: false, inTrash: false, sort: 'newest', limit: 10 };

function construct(name) {
  const proxy = globalThis.NitroModulesProxy;
  if (proxy == null || !proxy.hasHybridClass(name)) return undefined;
  const Class = proxy.getHybridClass(name);
  return new Class();
}

async function checkLibrary(library) {
  const changes = [];
  library.addOnChangedListener((change) => changes.push(change));
  const sawChange = (kind, id) =>
    changes.some((c) => c.kind === kind && c.assetIds.length === 1 && c.assetIds[0] === id);

  const page = await library.queryAssets(QUERY);
  expect(
    'libraryList',
    page.totalCount === 3 &&
      page.next === undefined &&
      page.assets.map((a) => a.id).join(',') === '3,2,1' &&
      page.assets[2].uri === 'image://roll/1' &&
      page.assets[2].thumbnailUri === 'image://roll/1?thumb' &&
      page.assets[2].widthPx === 4 &&
      page.assets[2].heightPx === 2 &&
      page.assets[2].kind === 'photo' &&
      page.assets[2].isTrashed === false
  );
  useFixture.setState({ assetUri: page.assets[2].uri });

  await library.trash(['2']);
  const trashed = await library.queryAssets({ ...QUERY, inTrash: true });
  expect(
    'libraryTrash',
    trashed.assets.length === 1 &&
      trashed.assets[0].id === '2' &&
      trashed.assets[0].isTrashed &&
      trashed.assets[0].trashExpiresAtMs === 5000 &&
      (await settled(() => sawChange('updated', '2')))
  );

  await library.deletePermanently(['3']);
  const left = await library.queryAssets(QUERY);
  expect(
    'libraryErase',
    left.assets.map((a) => a.id).join(',') === '1' &&
      (await settled(() => sawChange('removed', '3')))
  );

  // The fake host has no favourites and reports four more photos of room.
  const capacity = await library.getCapacity();
  expect(
    'libraryCapability',
    capacity.totalBytes === 1000 &&
      capacity.freeBytes === 400 &&
      capacity.libraryBytes === 600 &&
      library.canFavorite === false &&
      (await rejectionCode(library.setFavorite(['1'], true))) === 'library/favorite-failed' &&
      (await rejectionCode(library.trash(['77']))) === 'library/file-missing'
  );

  // Photo 1, the one left outside the trash, is a screenshot.
  const albums = await library.getAlbums();
  const inAlbum = async (albumId) =>
    (await library.queryAssets({ ...QUERY, albumId })).assets.map((a) => a.id).join(',');
  expect(
    'albums',
    albums.map((a) => `${a.id}:${a.title}:${a.assetCount}:${a.coverAssetId ?? '-'}`).join('|') ===
      'all:All photos:1:1|camera:Camera roll:0:-|screenshots:Screenshots:1:1' &&
      albums[0].coverThumbnailUri === 'image://roll/1?thumb' &&
      (await inAlbum('all')) === '1' &&
      (await inAlbum('screenshots')) === '1' &&
      (await inAlbum('camera')) === '' &&
      (await inAlbum('no-such-album')) === ''
  );
}

/** Change events arrive as their own JS task; give them a few turns. */
async function settled(condition) {
  for (let turn = 0; turn < 50 && !condition(); ++turn) {
    await new Promise((resolve) => setTimeout(resolve, 10));
  }
  return condition();
}

async function checkEditor(editor) {
  const session = await editor.openSession('1');
  expect(
    'editorOpen',
    session.sourceAssetId === '1' &&
      session.sourceWidthPx === 4 &&
      session.sourceHeightPx === 2 &&
      (await rejectionCode(editor.openSession('99'))) === 'editor/file-missing'
  );

  // Photo 1 is red on the left and blue on the right. Mono makes both grey;
  // cropping to the left half leaves only what was red.
  const leftHalf = { x: 0, y: 0, width: 0.5, height: 1 };
  const image = await session.renderPreview({ ...NEUTRAL, filter: 'mono', crop: leftHalf }, 64);
  const pixels = new Uint8Array(image.toArrayBuffer());
  const file = await session.renderPreviewToFile({ ...NEUTRAL, crop: leftHalf }, 64);
  expect(
    'editorPreview',
    image.width === 2 &&
      image.height === 2 &&
      pixels.length === 16 &&
      pixels[0] === pixels[1] &&
      pixels[1] === pixels[2] &&
      pixels[0] > 0 &&
      pixels[0] < 255 &&
      pixels[3] === 255 &&
      typeof file.uri === 'string' &&
      file.uri.startsWith('image://')
  );
  useFixture.setState({ previewUri: file.uri });

  // One clockwise quarter turn: the test checks the pixels the host was given.
  const copy = await session.exportCopy({ ...NEUTRAL, rotationQuarterTurns: 1 }, { quality: 0.9 });
  expect('editorExport', copy.assetId === '4' && copy.uri === 'image://roll/4');
  session.dispose();
}

async function checkCamera(factory) {
  if (
    factory.cameraPermissionStatus !== 'authorized' &&
    !(await factory.requestCameraPermission())
  ) {
    return fail('cameraCapture');
  }
  const devices = await factory.createDeviceFactory();
  const device = devices.getDefaultCamera('back');
  const session = await factory.createCameraSession(false);
  const output = factory.createPhotoOutput({
    targetResolution: { width: 360, height: 480 },
    containerFormat: 'jpeg',
    quality: 0.85,
    qualityPrioritization: 'balanced',
  });
  const before = await rejectionCode(output.capturePhotoToFile({}, {}));
  await session.configure([
    { input: device, outputs: [{ output, mirrorMode: 'auto' }], constraints: [] },
  ]);
  await session.start();
  // The fake stores the first shot as photo 5 and times the second one out.
  const file = await output.capturePhotoToFile({}, {});
  expect(
    'cameraCapture',
    before === 'session/disposed' &&
      devices.cameraDevices.length === 2 &&
      device.position === 'back' &&
      devices.getDefaultCamera('external') === undefined &&
      session.isRunning &&
      file.filePath === 'image://roll/5' &&
      file.width === 360 &&
      file.height === 480 &&
      file.containerFormat === 'jpeg' &&
      file.isRawPhoto === false
  );
  expect(
    'cameraCaptureFailed',
    (await rejectionCode(output.capturePhotoToFile({}, {}))) === 'r1/timeout'
  );
  await session.stop();
  expect(
    'cameraStop',
    !session.isRunning &&
      (await rejectionCode(output.capturePhotoToFile({}, {}))) === 'session/disposed' &&
      (await rejectionCode(factory.createCameraSession(true))) === 'session/start-failed'
  );
}

function listenToInput(input) {
  const seen = { command: undefined, steps: undefined };
  const check = () => {
    if (seen.command === 'action' && seen.steps === 3) {
      expect('input', input.hasWheel === true && input.hasShutterButton === false);
    }
  };
  // The wheel listener is added by the first command, so the test can send
  // the wheel before anything listens for it.
  input.addOnCommandListener((command) => {
    if (seen.command !== undefined) return;
    seen.command = command;
    input.addOnWheelListener((steps) => {
      seen.steps = steps;
      check();
    });
  });
}

function listenToR1(r1) {
  const first = r1.getSnapshot();
  const startedRight =
    r1.isR1 === true &&
    first.state === 'ready' &&
    first.facing === 'parked' &&
    first.boardTemperatureMilliC === 31000 &&
    first.lastFailure === undefined &&
    first.channelGeneration === 7;
  r1.addOnChangedListener((snapshot) => {
    // The test heats the fake camera after the capture checks are done.
    if (snapshot.state === 'too-hot') {
      expect(
        'r1Status',
        startedRight &&
          snapshot.boardTemperatureMilliC === 71000 &&
          snapshot.lastFailure === 'timeout'
      );
    }
  });
}

async function run() {
  const objects = {
    library: construct('marathon.MediaLibrary'),
    editor: construct('marathon.PhotoEditor'),
    input: construct('marathon.MediaInput'),
    r1: construct('marathon.R1CameraStatus'),
    camera: construct('camera.CameraFactory'),
  };
  const all = Object.values(objects).every((object) => object !== undefined);
  expect('nitro', all);
  if (!all) return;
  listenToInput(objects.input);
  listenToR1(objects.r1);
  const guarded = (names, work) => work().catch(() => names.forEach(fail));
  await guarded(['libraryList', 'libraryTrash', 'libraryErase', 'libraryCapability', 'albums'], () =>
    checkLibrary(objects.library)
  );
  await guarded(['editorOpen', 'editorPreview', 'editorExport'], () => checkEditor(objects.editor));
  await guarded(['cameraCapture', 'cameraCaptureFailed', 'cameraStop'], () =>
    checkCamera(objects.camera)
  );
}

const COLORS = { undefined: '#808080', true: '#00ff00', false: '#ff0000' };

function EmbedMediaFixture() {
  const results = useFixture((state) => state.results);
  const assetUri = useFixture((state) => state.assetUri);
  const previewUri = useFixture((state) => state.previewUri);
  return (
    <View style={{ flex: 1, backgroundColor: '#ffffff' }}>
      {CHECKS.map((name, index) => (
        <View
          key={name}
          style={{
            position: 'absolute',
            left: 4 + (index % 10) * 20,
            top: 4 + Math.floor(index / 10) * 20,
            width: 16,
            height: 16,
            backgroundColor: COLORS[String(results[name])],
          }}
        />
      ))}
      {assetUri !== undefined && (
        <Image
          source={{ uri: assetUri }}
          style={{ position: 'absolute', left: 4, top: 100, width: 40, height: 40 }}
        />
      )}
      <CameraPreview
        style={{ position: 'absolute', left: 120, top: 100, width: 40, height: 40 }}
      />
      {previewUri !== undefined && (
        <Image
          source={{ uri: previewUri }}
          style={{ position: 'absolute', left: 60, top: 100, width: 40, height: 40 }}
        />
      )}
    </View>
  );
}

AppRegistry.registerComponent('EmbedMediaFixture', () => EmbedMediaFixture);
run();
