'use strict';

const fs = require('node:fs');
const path = require('node:path');

const replacements = [
  {
    suffix: '/react-native-worklets/src/runLoop/uiRuntime/requestAnimationFrame.ts',
    version: '0.13.1',
    file: path.join(__dirname, 'requestAnimationFrame.ts'),
  },
  {
    suffix: '/react-native-reanimated/src/mappers.native.ts',
    version: '4.7.1',
    file: path.join(__dirname, 'mappers.native.ts'),
  },
];

// Each replacement retains the upstream file's imports. Resolve those from
// its original package so pnpm consumers use the same copy and dependencies.
/** @typedef {(context: any, moduleName: string, platform: string | null) => any} Resolver */
/** @param {Resolver} fallback @returns {Resolver} */
function createAnimationResolveRequest(fallback) {
  const originals = new Map();
  return function resolveRequest(context, moduleName, platform) {
    if (platform !== 'qnx') return fallback(context, moduleName, platform);
    const origin = originals.get(context.originModulePath);
    const result = fallback(
      origin ? { ...context, originModulePath: origin } : context,
      moduleName,
      platform
    );
    if (result?.type !== 'sourceFile') return result;
    const file = result.filePath.replace(/\\/g, '/');
    const replacement = replacements.find(({ suffix }) => file.endsWith(suffix));
    if (!replacement) return result;
    const previous = originals.get(replacement.file);
    // An overlay is a single Metro module identity. If a second physical
    // copy resolves in a monorepo, keep its own module and dependency graph.
    if (previous && previous !== result.filePath) return result;
    if (!previous) {
      const root = file.slice(0, file.lastIndexOf('/src/'));
      if (
        JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8')).version !==
        replacement.version
      ) {
        return result;
      }
      originals.set(replacement.file, result.filePath);
    }
    return { type: 'sourceFile', filePath: replacement.file };
  };
}

module.exports = { createAnimationResolveRequest };
