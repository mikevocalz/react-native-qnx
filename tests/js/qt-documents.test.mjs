// @ts-nocheck: a private CommonJS loader substitutes only the native RN event bus.
import assert from 'node:assert/strict';
import { EventEmitter } from 'node:events';
import { readFileSync } from 'node:fs';

const bus = new EventEmitter();
const host = {
  findNodeHandle: (target) => target.tag,
  DeviceEventEmitter: {
    addListener(name, callback) {
      bus.on(name, callback);
      return { remove: () => bus.off(name, callback) };
    },
  },
};
const source = readFileSync(
  new URL('../../packages/react-native-qnx/qt/documents.js', import.meta.url),
  'utf8'
);
const commands = [];
const globals = {};
const mod = {};
new Function('module', 'require', 'globalThis', source)(
  mod,
  (id) => {
    assert.equal(id, 'react-native');
    return host;
  },
  globals
);
const { createQtDocumentSources } = mod.exports;
const disabled = createQtDocumentSources();
await assert.rejects(disabled.documentSource.pick(), /unavailable/);
disabled.dispose();

globals.__rnqnxDocumentCommand = (...args) => {
  commands.push(args);
  return true;
};
const a = createQtDocumentSources(),
  b = createQtDocumentSources();
const emit = (id, kind, files = []) =>
  bus.emit('rnqnxDocuments', JSON.stringify({ id, kind, files }));
const png = { name: 'Draft.PNG', uri: 'file:///Draft.PNG', mimeType: 'image/png' };
const txt = { name: 'notes.txt', uri: 'file:///notes.txt', mimeType: 'text/plain' };
const first = a.documentSource.pick({ multiple: true, accept: '.png, text/*' });
const [, firstId] = commands.at(-1);
assert.deepEqual(commands.at(-1), ['pick', firstId, 0, true]);
const second = b.documentSource.pick({ accept: 'image/png' });
const [, secondId] = commands.at(-1);
assert.notEqual(firstId, secondId);
bus.emit('rnqnxDocuments', '{');
emit(secondId, 'picked', [txt, png, png]);
emit(firstId, 'picked', [png, txt]);
assert.deepEqual(await first, [png, txt]);
assert.deepEqual(await second, [png]);
const cancel = a.documentSource.pick();
emit(commands.at(-1)[1], 'picked');
assert.deepEqual(await cancel, []);
const invalid = a.documentSource.pick();
emit(commands.at(-1)[1], 'picked', [{ ...png, uri: 'https://example.com/image.png' }]);
await assert.rejects(invalid, /Invalid Qt/);
const busy = a.documentSource.pick();
emit(commands.at(-1)[1], 'error');
await assert.rejects(busy, /Qt document request failed/);

const events = [];
const receiver = {
  enter: () => events.push('enter'),
  leave: () => events.push('leave'),
  drop: (e) => events.push(e),
  error: (e) => events.push(e.message),
};
a.dropSource.subscribe({ tag: null }, receiver)();
assert.match(events.pop(), /mounted/);
const detach = a.dropSource.subscribe({ tag: 33 }, receiver);
const [, targetId] = commands.at(-1);
assert.deepEqual(commands.at(-1), ['attach', targetId, 33, false]);
emit(targetId, 'enter');
emit(targetId, 'leave');
emit(targetId, 'drop', [png]);
detach();
detach();
emit(targetId, 'enter');
assert.deepEqual(events, [
  'enter',
  'leave',
  { assets: [{ uri: png.uri, fileName: png.name, type: png.mimeType }] },
]);
assert.deepEqual(commands.at(-1), ['detach', targetId, 0, false]);
assert.equal(commands.filter(([op]) => op === 'detach').length, 1);

const pending = b.documentSource.pick();
const [, pendingId] = commands.at(-1);
const disposeTarget = b.dropSource.subscribe({ tag: 44 }, receiver);
b.dispose();
b.dispose();
disposeTarget();
assert.deepEqual(await pending, []);
assert.deepEqual(commands.at(-2), ['cancel', pendingId, 0, false]);
assert.equal(commands.at(-1)[0], 'detach');
await assert.rejects(b.documentSource.pick(), /disposed/);
emit(pendingId, 'picked', [txt]);
a.dispose();
assert.equal(bus.listenerCount('rnqnxDocuments'), 0);
console.log(
  'Qt document sources: filtering, errors, cancellation, isolated subscriptions and cleanup passed'
);
