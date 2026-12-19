'use strict';

const { findNodeHandle } = require('react-native');

// The native side is the QnxDocuments Nitro v1 class
// (packages/qnx-nitro-runtime/specs/QnxDocuments.nitro.ts). It works with
// JavaScript on the GUI thread and with JavaScript on its own thread.

function coded(code, message) {
  const error = new Error(message);
  error.code = code;
  return error;
}

// Native rejections and throws carry `CODE: reason`; the code becomes error.code.
// Nitro puts `Class.method(...): ` in front of a synchronous throw.
function mapError(error) {
  const message = error instanceof Error ? error.message : String(error);
  const match = /^(?:[\w$.]+\(\.\.\.\): )?([A-Z][A-Z_]+): ([\s\S]*)$/.exec(message);
  if (match === null) return error instanceof Error ? error : new Error(message);
  return coded(match[1], match[2]);
}

function createNative() {
  try {
    return { native: require('@rn-qnx/qnx-nitro-runtime').createQnxDocuments() };
  } catch (error) {
    const mapped = mapError(error);
    if (mapped.code === 'DOCUMENTS_UNAVAILABLE') return { failure: mapped };
    // Not registered, or the runtime package is missing from this app.
    return {
      failure: coded(
        'DOCUMENTS_UNAVAILABLE',
        'Qt documents need a host built with RNQNX_ENABLE_QT_DOCUMENTS: ' + mapped.message
      ),
    };
  }
}

function checkedFiles(files) {
  if (!Array.isArray(files)) throw new Error('Missing Qt document list');
  return files.map((file) => {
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
  const { native, failure } = createNative();
  // Native drop target id -> subscription state, for dispose().
  const targets = new Map();
  let disposed = false;
  const disposedError = () => coded('DOCUMENTS_DISPOSED', 'Qt document sources disposed');

  const documentSource = {
    async pick({ accept = '', multiple = false } = {}) {
      if (disposed) throw disposedError();
      if (failure) throw failure;
      const matches = filterFor(accept);
      let files;
      try {
        files = await native.pick(multiple === true);
      } catch (error) {
        throw mapError(error);
      }
      const accepted = checkedFiles(files).filter(matches);
      return multiple ? accepted : accepted.slice(0, 1);
    },
  };

  const dropSource = {
    subscribe(target, events) {
      const state = { removed: false };
      let id;
      try {
        if (disposed) throw disposedError();
        if (failure) throw failure;
        const tag = findNodeHandle(target);
        if (!Number.isSafeInteger(tag) || tag <= 0)
          throw new Error('Qt drop target must be mounted');
        id = native.addDropTarget(tag, (kind, message, names, uris, mimeTypes) => {
          if (state.removed) return;
          if (kind === 'error') {
            // The native attach failed; nothing is left to detach.
            state.removed = true;
            targets.delete(id);
            events.error(coded('DROP_TARGET_FAILED', message));
          } else if (kind === 'enter') events.enter();
          else if (kind === 'leave') events.leave();
          else if (kind === 'drop') {
            let files;
            try {
              files = checkedFiles(
                names.map((name, i) => ({ name, uri: uris[i], mimeType: mimeTypes[i] }))
              );
            } catch (error) {
              events.error(error);
              return;
            }
            // DropZone owns accept, allowedMimeTypes and optional base64 reads.
            events.drop({
              assets: files.map(({ uri, name, mimeType }) => ({
                uri,
                fileName: name,
                type: mimeType,
              })),
            });
          }
        });
        targets.set(id, state);
      } catch (error) {
        state.removed = true;
        events.error(mapError(error));
      }
      return () => {
        if (state.removed) return;
        state.removed = true;
        if (targets.delete(id)) native.removeDropTarget(id);
      };
    },
  };

  function dispose() {
    if (disposed) return;
    disposed = true;
    if (!native) return;
    // Unfinished picks resolve to an empty list.
    native.cancelPicks();
    for (const [id, state] of targets) {
      state.removed = true;
      native.removeDropTarget(id);
    }
    targets.clear();
  }

  return { documentSource, dropSource, dispose };
}
module.exports = { createQtDocumentSources };
