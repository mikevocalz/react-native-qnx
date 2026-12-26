// SPDX-License-Identifier: MIT
// A package asset in a pnpm app is served from a query parameter that Metro
// reads with URLSearchParams, where `+` means a space.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import vm from 'node:vm';

const source = await readFile(
  path.resolve('packages/react-native-qnx/Libraries/Image/Image.js'),
  'utf8'
);

/** The source list Image hands to the native component. @param {unknown} resolved */
function nativeSource(resolved) {
  const module = { exports: /** @type {any} */ ({}) };
  vm.runInNewContext(source, {
    module,
    require: (/** @type {string} */ name) => {
      if (name === 'react')
        return { createElement: (/** @type {unknown} */ _, /** @type {unknown} */ props) => props };
      if (name.endsWith('/resolveAssetSource')) return { default: () => resolved };
      return { default: 'RCTImageView' };
    },
  });
  return module.exports.default({ source: 1 }).source[0];
}

test('a packager asset keeps its pnpm path through Metro query parsing', () => {
  const file = './node_modules/.pnpm/react-native@0.88.2_@babel+core@7/node_modules/a/close.png';
  const asset = {
    __packager_asset: true,
    scale: 1,
    uri: `http://127.0.0.1:8081/assets/?unstable_path=${file}?platform=qnx&hash=1`,
  };
  const sent = nativeSource(asset);
  const received = new URL(sent.uri).searchParams.get('unstable_path');
  assert.equal(received, `${file}?platform=qnx`);
  assert.equal(sent.scale, 1);
  assert.ok(asset.uri.includes('+'), 'the shared asset record is not changed');
});

test('other sources keep their URL', () => {
  for (const image of [
    { uri: 'https://example.org/a+b.png?q=1+2' },
    { __packager_asset: true, uri: 'file:///app/assets/a+b.png' },
    { __packager_asset: true, uri: 'http://127.0.0.1:8081/assets/a.png' },
  ])
    assert.equal(nativeSource(image).uri, image.uri);
});
