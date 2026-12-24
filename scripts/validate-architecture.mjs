#!/usr/bin/env node

import { stat } from 'node:fs/promises';
import path from 'node:path';

const expected = [
  'apps/component-conformance',
  'apps/expo-router-example',
  'apps/native-service-demo',
  'apps/performance-lab',
  'apps/rn-playground',
  'native/common',
  'native/platform/linux-host',
  'native/platform/macos-host',
  'native/platform/qnx/application',
  'native/platform/qnx/screen',
  'native/testing',
  'packages/expo-modules-core-qnx',
  'packages/expo-qnx',
  'packages/expo-qnx-autolinking',
  'packages/expo-qnx-config-plugins',
  'packages/metro-config-qnx',
  'packages/qnx-devtools',
  'packages/qnx-nitro-runtime',
  'packages/react-native-qnx',
  'packages/react-native-qnx-cli',
  'packages/react-native-qnx-codegen',
  'template/qnx',
  'cmake/dependencies',
  'cmake/modules',
  'vnext/cmake',
  'vnext/probes/cxx20',
  'scripts',
  'cmake',
  'docs',
  'tests',
];

const expectedFiles = [
  'apps/expo-router-example/package.json',
  'apps/expo-router-example/app.json',
  'apps/expo-router-example/index.js',
  'apps/expo-router-example/app-ctx.js',
  'apps/expo-router-example/metro.config.js',
  'apps/expo-router-example/babel.config.js',
  'apps/expo-router-example/app/_layout.js',
  'apps/expo-router-example/app/notes/index.js',
  'apps/expo-router-example/app/notes/review.js',
  'apps/expo-router-example/app/notes/_layout.js',
  'CMakeLists.txt',
  'CMakePresets.json',
  'CHANGELOG.md',
  'CONTRIBUTING.md',
  'NOTES.md',
  'TODO.md',
  'package.json',
  'pnpm-lock.yaml',
  'pnpm-workspace.yaml',
  'native/platform/qnx/application/main.cpp',
  'native/platform/qnx/screen/QnxScreenSurface.cpp',
  'native/platform/qnx/screen/QnxScreenSurface.h',
  'docs/handoff/QNX_VALIDATION_QUEUE.md',
  'docs/cited-seams.md',
  'docs/packaging.md',
  'docs/toolchain.md',
  'scripts/validate-g0-a.sh',
  'scripts/run-cpp-host-tests.mjs',
  'scripts/validate-dependencies.mjs',
  'tests/cpp/QnxScreenSurfaceHostTest.cpp',
  'vnext/cmake/qnx-aarch64le.toolchain.cmake',
  'vnext/probes/cxx20/main.cpp',
  'template/qnx/index.js',
  'packages/react-native-qnx-cli/src/cli.mjs',
  'cmake/dependencies/.gitkeep',
  'cmake/modules/.gitkeep',
];

const trackedScaffolds = [
  'apps/component-conformance',
  'apps/native-service-demo',
  'apps/performance-lab',
  'apps/rn-playground',
  'native/common',
  'native/platform/linux-host',
  'native/platform/macos-host',
  'native/testing',
  'packages/expo-modules-core-qnx',
  'packages/expo-qnx',
  'packages/expo-qnx-autolinking',
  'packages/expo-qnx-config-plugins',
  'packages/metro-config-qnx',
  'packages/qnx-devtools',
  'packages/qnx-nitro-runtime',
  'packages/react-native-qnx',
  'packages/react-native-qnx-codegen',
  'cmake/dependencies',
  'cmake/modules',
];

async function main() {
  const root = process.cwd();
  for (const rel of expected) {
    const full = path.join(root, rel);
    const s = await stat(full);
    if (!s.isDirectory()) {
      throw new Error(`${rel} is not a directory`);
    }
  }
  for (const rel of expectedFiles) {
    const full = path.join(root, rel);
    const s = await stat(full);
    if (!s.isFile()) {
      throw new Error(`${rel} is not a file`);
    }
  }
  // A scaffold keeps its directory with a .gitkeep or a README.md that explains it.
  for (const rel of trackedScaffolds) {
    const markers = ['.gitkeep', 'README.md'].map((name) => path.join(root, rel, name));
    const found = await Promise.all(
      markers.map((marker) =>
        stat(marker).then(
          (s) => s.isFile(),
          () => false
        )
      )
    );
    if (!found.includes(true)) {
      throw new Error(`${rel} has neither a .gitkeep nor a README.md`);
    }
  }
  console.log('validate:architecture passed.');
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
