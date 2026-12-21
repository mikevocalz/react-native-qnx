// @ts-nocheck: a private CommonJS loader substitutes react-native and the Nitro class.
// The JS half of the documents API over a fake QnxDocuments Nitro object:
// filtering, error codes, cancellation, isolated subscriptions and cleanup.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const source = readFileSync(
  new URL('../../packages/react-native-qnx/qt/documents.js', import.meta.url),
  'utf8'
);
const runtime = {
  construct: () => {
    throw new Error('QnxDocuments is not registered');
  },
};
const mod = {};
new Function('module', 'require', 'globalThis', source)(
  mod,
  (id) => {
    if (id === 'react-native') return { findNodeHandle: (target) => target.tag };
    assert.equal(id, '@rn-qnx/qnx-nitro-runtime');
    return { createQnxDocuments: () => runtime.construct() };
  },
  {}
);
const { createQtDocumentSources } = mod.exports;

// Not registered at all, then registered but not installed by the host.
const missing = createQtDocumentSources();
await assert.rejects(missing.documentSource.pick(), { code: 'DOCUMENTS_UNAVAILABLE' });
missing.dispose();
runtime.construct = () => {
  throw new Error('DOCUMENTS_UNAVAILABLE: the host installed no document services');
};
const uninstalled = createQtDocumentSources();
await assert.rejects(uninstalled.documentSource.pick(), {
  code: 'DOCUMENTS_UNAVAILABLE',
  message: /no document services/,
});
const unavailableErrors = [];
uninstalled.dropSource.subscribe({ tag: 5 }, { error: (e) => unavailableErrors.push(e.code) })();
assert.deepEqual(unavailableErrors, ['DOCUMENTS_UNAVAILABLE']);

// One fake native object per owner, like `new QnxDocuments()`.
const natives = [];
let nextId = 0;
runtime.construct = () => {
  const native = {
    calls: [],
    picks: [],
    listeners: new Map(),
    pick(multiple) {
      this.calls.push(['pick', multiple]);
      return new Promise((resolve, reject) => this.picks.push({ resolve, reject }));
    },
    cancelPicks() {
      this.calls.push(['cancelPicks']);
      for (const pick of this.picks.splice(0)) pick.resolve([]);
    },
    addDropTarget(tag, listener) {
      if (tag === 99) throw new Error('QnxDocuments.addDropTarget(...): INVALID_ARGUMENT: tag');
      const id = ++nextId;
      this.calls.push(['addDropTarget', tag, id]);
      this.listeners.set(id, listener);
      return id;
    },
    removeDropTarget(id) {
      this.calls.push(['removeDropTarget', id]);
      this.listeners.delete(id);
    },
  };
  natives.push(native);
  return native;
};
// Like QnxDocumentsBackend: an error on a target means the attach failed and
// the native side forgets the target.
const emit = (native, id, kind, files = [], message = '') => {
  const listener = native.listeners.get(id);
  if (kind === 'error') native.listeners.delete(id);
  listener?.(
    kind,
    message,
    files.map((f) => f.name),
    files.map((f) => f.uri),
    files.map((f) => f.mimeType)
  );
};

const a = createQtDocumentSources();
const b = createQtDocumentSources();
const [nativeA, nativeB] = natives;
assert.notEqual(nativeA, nativeB);
const png = { name: 'Draft.PNG', uri: 'file:///Draft.PNG', mimeType: 'image/png' };
const txt = { name: 'notes.txt', uri: 'file:///notes.txt', mimeType: 'text/plain' };

const first = a.documentSource.pick({ multiple: true, accept: '.png, text/*' });
const second = b.documentSource.pick({ accept: 'image/png' });
assert.deepEqual(nativeA.calls.at(-1), ['pick', true]);
assert.deepEqual(nativeB.calls.at(-1), ['pick', false]);
nativeB.picks.shift().resolve([txt, png, png]);
nativeA.picks.shift().resolve([png, txt]);
assert.deepEqual(await first, [png, txt]);
assert.deepEqual(await second, [png]);
const cancel = a.documentSource.pick();
nativeA.picks.shift().resolve([]);
assert.deepEqual(await cancel, []);
const invalid = a.documentSource.pick();
nativeA.picks.shift().resolve([{ ...png, uri: 'https://example.com/image.png' }]);
await assert.rejects(invalid, /Invalid Qt/);
const busy = a.documentSource.pick();
nativeA.picks.shift().reject(new Error('DOCUMENT_PICK_FAILED: Another document picker is open'));
await assert.rejects(busy, {
  code: 'DOCUMENT_PICK_FAILED',
  message: 'Another document picker is open',
});

const events = [];
const receiver = {
  enter: () => events.push('enter'),
  leave: () => events.push('leave'),
  drop: (e) => events.push(e),
  error: (e) => events.push(e.code ?? e.message),
};
a.dropSource.subscribe({ tag: null }, receiver)();
assert.match(events.pop(), /mounted/);
const detach = a.dropSource.subscribe({ tag: 33 }, receiver);
const [, tag, targetId] = nativeA.calls.at(-1);
assert.equal(tag, 33);
emit(nativeA, targetId, 'enter');
emit(nativeA, targetId, 'leave');
emit(nativeA, targetId, 'drop', [png]);
emit(nativeA, targetId, 'drop', [{ ...png, uri: 'ftp://x/y' }]);
detach();
detach();
emit(nativeA, targetId, 'enter');
assert.deepEqual(events.splice(0), [
  'enter',
  'leave',
  { assets: [{ uri: png.uri, fileName: png.name, type: png.mimeType }] },
  'Invalid Qt document',
]);
assert.equal(nativeA.calls.filter(([op]) => op === 'removeDropTarget').length, 1);

// A failed native attach reports once and leaves nothing to detach.
const failed = a.dropSource.subscribe({ tag: 34 }, receiver);
const failedId = nativeA.calls.at(-1)[2];
emit(nativeA, failedId, 'error', [], 'No mounted view has this tag');
failed();
assert.deepEqual(events.splice(0), ['DROP_TARGET_FAILED']);

const pending = b.documentSource.pick();
const disposeTarget = b.dropSource.subscribe({ tag: 44 }, receiver);
const disposedId = nativeB.calls.at(-1)[2];
b.dispose();
b.dispose();
disposeTarget();
assert.deepEqual(await pending, []);
assert.deepEqual(
  nativeB.calls.slice(-2).map(([op]) => op),
  ['cancelPicks', 'removeDropTarget']
);
assert.equal(nativeB.calls.filter(([op]) => op === 'cancelPicks').length, 1);
emit(nativeB, disposedId, 'enter');
assert.deepEqual(events, []);
await assert.rejects(b.documentSource.pick(), { code: 'DOCUMENTS_DISPOSED' });
const prefixed = [];
a.dropSource.subscribe({ tag: 99 }, { error: (e) => prefixed.push([e.code, e.message]) });
assert.deepEqual(prefixed, [['INVALID_ARGUMENT', 'tag']]);
const late = [];
b.dropSource.subscribe({ tag: 45 }, { error: (e) => late.push(e.code) });
assert.deepEqual(late, ['DOCUMENTS_DISPOSED']);
a.dispose();
assert.equal(nativeA.listeners.size, 0);
console.log(
  'Qt document sources: Nitro class, filtering, error codes, cancellation, isolated subscriptions and cleanup passed'
);
