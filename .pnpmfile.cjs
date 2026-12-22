'use strict';

// typescript-eslint 8.76 needs TypeScript's JavaScript API, declared as the
// peer `typescript@>=4.8.4 <6.1.0`. This repository's `typescript` is 7.0.2,
// which ships only the native compiler and no JavaScript API. Give the
// typescript-eslint packages the official 6.x API package instead (the one the
// codegen scripts already use) as their own dependency, so the root
// `typescript` stays the TypeScript 7 compiler for everything else.
// Remove this hook once typescript-eslint supports TypeScript 7.0's API.
const TYPESCRIPT_API = 'npm:@typescript/typescript6@6.0.2';
const USES_TYPESCRIPT_API = /^(?:typescript-eslint|@typescript-eslint\/.+|ts-api-utils)$/;

function readPackage(pkg) {
  if (USES_TYPESCRIPT_API.test(pkg.name) && pkg.peerDependencies?.typescript) {
    delete pkg.peerDependencies.typescript;
    pkg.dependencies = { ...pkg.dependencies, typescript: TYPESCRIPT_API };
  }
  return pkg;
}

module.exports = { hooks: { readPackage } };
