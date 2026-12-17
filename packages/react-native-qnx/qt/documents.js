'use strict';

const { DeviceEventEmitter, findNodeHandle } = require('react-native');

// IDs are shared by all screens in this runtime. Never reassign a stale attachment ID.
let sequence = 0;
function allocateId() {
  if (sequence >= 0x7fffffff) throw new Error('Qt document request IDs exhausted');
  return ++sequence;
}

function filesFrom(event) {
  if (!Array.isArray(event.files)) throw new Error('Missing Qt document list');
  return event.files.map((file) => {
    if (
      !file ||
      typeof file.name !== 'string' ||
      !file.name ||
      typeof file.uri !== 'string' ||
      !file.uri.startsWith('file:///') ||
      typeof file.mimeType !== 'string'
    )
      throw new Error('Invalid Qt document');
    return {
      name: file.name,
      uri: file.uri,
      mimeType: file.mimeType || 'application/octet-stream',
    };
  });
}

function filterFor(accept) {
  const rules = accept
    .toLowerCase()
    .split(',')
    .map((rule) => rule.trim())
    .filter(Boolean);
  return (file) =>
    !rules.length ||
    rules.some((rule) => {
      const type = file.mimeType.toLowerCase();
      if (rule.startsWith('.')) return file.name.toLowerCase().endsWith(rule);
      if (rule.endsWith('/*')) return type.startsWith(rule.slice(0, -1));
      return type === rule;
    });
}

function createQtDocumentSources() {
  const requests = new Map();
  const targets = new Map();
  let disposed = false;
  const command = globalThis.__rnqnxDocumentCommand;
  const unavailable = () => new Error('Qt document commands unavailable or rejected by the host');
  function send(op, id, tag = 0, multiple = false) {
    return typeof command === 'function' && command(op, id, tag, multiple) === true;
  }
  function receive(payload) {
    if (disposed || typeof payload !== 'string') return;
    let event;
    try {
      event = JSON.parse(payload);
    } catch {
      return;
    }
    if (!Number.isInteger(event?.id)) return;
    const failure = () =>
      new Error(typeof event.message === 'string' ? event.message : 'Qt document request failed');
    const request = requests.get(event.id);
    if (request && (event.kind === 'picked' || event.kind === 'error')) {
      requests.delete(event.id);
      if (event.kind === 'error') return request.reject(failure());
      try {
        const files = filesFrom(event).filter(request.matches);
        request.resolve(request.multiple ? files : files.slice(0, 1));
      } catch (error) {
        request.reject(error);
      }
      return;
    }
    const target = targets.get(event.id);
    if (!target) return;
    const { events } = target;
    if (event.kind === 'error') events.error(failure());
    else if (event.kind === 'enter') events.enter();
    else if (event.kind === 'leave') events.leave();
    else if (event.kind === 'drop') {
      let files;
      try {
        files = filesFrom(event);
      } catch (error) {
        events.error(error);
        return;
      }
      // DropZone owns accept, allowedMimeTypes and optional base64 reads.
      events.drop({
        assets: files.map(({ uri, name, mimeType }) => ({ uri, fileName: name, type: mimeType })),
      });
    }
  }
  const listener = DeviceEventEmitter.addListener('rnqnxDocuments', receive);
  const documentSource = {
    async pick({ accept = '', multiple = false } = {}) {
      if (disposed) throw new Error('Qt document sources disposed');
      const id = allocateId();
      const matches = filterFor(accept);
      return new Promise((resolve, reject) => {
        requests.set(id, { resolve, reject, multiple, matches });
        try {
          if (!send('pick', id, 0, multiple)) throw unavailable();
        } catch (error) {
          requests.delete(id);
          reject(error);
        }
      });
    },
  };
  const dropSource = {
    subscribe(target, events) {
      const id = allocateId();
      try {
        if (disposed) throw new Error('Qt document sources disposed');
        const tag = findNodeHandle(target);
        if (!Number.isSafeInteger(tag) || tag <= 0)
          throw new Error('Qt drop target must be mounted');
        targets.set(id, { events });
        if (!send('attach', id, tag)) throw unavailable();
      } catch (error) {
        targets.delete(id);
        events.error(error);
      }
      return () => {
        if (targets.delete(id)) send('detach', id);
      };
    },
  };
  function dispose() {
    if (disposed) return;
    disposed = true;
    listener.remove();
    for (const [id, request] of requests) {
      request.resolve([]);
      send('cancel', id);
    }
    requests.clear();
    for (const id of targets.keys()) send('detach', id);
    targets.clear();
  }
  return { documentSource, dropSource, dispose };
}
module.exports = { createQtDocumentSources };
