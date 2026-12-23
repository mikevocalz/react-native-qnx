// ESLint flat config (https://eslint.org/docs/latest/use/configure/configuration-files).
// `pnpm lint` runs Prettier's check and then this. docs-site/ keeps its own config.
import js from '@eslint/js';
import { defineConfig, globalIgnores } from 'eslint/config';
import reactHooks from 'eslint-plugin-react-hooks';
import globals from 'globals';
import tseslint from 'typescript-eslint';

const TS = ['**/*.{ts,tsx,mts,cts}'];
const JSX = ['**/*.{jsx,tsx}'];

// The TypeScript projects that scripts/typecheck.mjs runs. Type-aware rules use
// the nearest tsconfig.json through the project service; these files have none
// of their own, so they name their project here.
const TS_PROJECTS = {
  'packages/react-native-qnx/svg/overlay/**/*.{ts,tsx}':
    'packages/react-native-qnx/tsconfig.svg-overlay.json',
  'tests/types/public-api.ts': 'tests/types/public-api.tsconfig.json',
  'tests/types/metro-config.ts': 'tests/types/metro-config.tsconfig.json',
  'tests/types/adaptive.ts': 'tests/types/adaptive.tsconfig.json',
  'packages/expo-modules-core-qnx/index.d.ts': 'tsconfig.declarations.json',
  'packages/expo-qnx-autolinking/src/index.d.ts': 'tsconfig.declarations.json',
  'packages/expo-qnx-config-plugins/index.d.ts': 'tsconfig.declarations.json',
};

// Packages another workstream owns. They are linted, but their findings are
// reported as warnings here instead of edited (see CONTRIBUTING.md).
const READ_ONLY = [
  'packages/expo-*/**',
  'packages/react-native-qnx-cli/**',
  'packages/qnx-devtools/**',
  'template/**',
];

export default defineConfig([
  globalIgnores([
    '**/node_modules/',
    '**/build/',
    'artifacts/',
    'docs/evidence/',
    // Next.js site with its own ESLint config and install.
    'docs-site/',
    'vnext/generated/',
    // Generated from react-native-svg 15.16.2 by scripts/qt-rnsvg-codegen.mjs.
    'packages/react-native-qnx/svg/overlay/fabric/',
    // Upstream react-native-reanimated/worklets copies that Metro swaps in.
    'packages/metro-config-qnx/src/animation/*.ts',
    // Third-party source kept byte-identical for license compliance.
    'native/app-identity/fonts/',
  ]),

  {
    linterOptions: {
      reportUnusedDisableDirectives: 'error',
      reportUnusedInlineConfigs: 'error',
    },
  },

  {
    name: 'rnqnx/javascript',
    extends: [js.configs.recommended],
    languageOptions: {
      ecmaVersion: 'latest',
      sourceType: 'module',
      parserOptions: { ecmaFeatures: { jsx: true } },
      globals: { ...globals.node },
    },
    rules: {
      // `_`-prefixed names are deliberately unused (callback positions, rest
      // siblings). `React` must be in scope for JSX: the JS tests compile app
      // sources with Babel's classic JSX runtime (tests/js/helpers/gallery-loader.cjs).
      'no-unused-vars': [
        'error',
        {
          args: 'after-used',
          argsIgnorePattern: '^_',
          varsIgnorePattern: '^(?:_|React$)',
          caughtErrors: 'none',
          ignoreRestSiblings: true,
        },
      ],
      // Control characters in these regular expressions are deliberate: they
      // strip terminal escapes and reject control bytes in validated input.
      'no-control-regex': 'off',
    },
  },
  { files: ['**/*.cjs'], languageOptions: { sourceType: 'commonjs' } },

  // React Native sources: the app and platform JavaScript that Metro bundles.
  {
    name: 'rnqnx/react-native',
    files: [
      'apps/**/*.{js,jsx,ts,tsx}',
      'packages/**/*.{js,jsx,ts,tsx}',
      'template/**/*.{js,jsx,ts,tsx}',
      'tests/fixtures/**/*.{js,jsx}',
    ],
    ignores: [
      'packages/*/src/**/*.mjs',
      'packages/react-native-qnx-cli/**',
      'tests/fixtures/js-thread/**',
      'tests/fixtures/nitro-qt/**',
    ],
    languageOptions: {
      globals: { ...globals.browser, ...globals.commonjs, __DEV__: 'readonly' },
    },
  },

  // TypeScript, type-aware where a project covers the file.
  {
    name: 'rnqnx/typescript',
    files: TS,
    extends: [tseslint.configs.recommendedTypeChecked],
    languageOptions: {
      parserOptions: {
        projectService: true,
        tsconfigRootDir: import.meta.dirname,
      },
    },
    rules: {
      '@typescript-eslint/no-unused-vars': [
        'error',
        { argsIgnorePattern: '^_', varsIgnorePattern: '^(?:_|React$)', ignoreRestSiblings: true },
      ],
      '@typescript-eslint/consistent-type-imports': ['error', { fixStyle: 'inline-type-imports' }],
    },
  },
  ...Object.entries(TS_PROJECTS).map(([files, project]) => ({
    files: [files],
    languageOptions: {
      parserOptions: { projectService: false, project, tsconfigRootDir: import.meta.dirname },
    },
  })),

  // Rules of Hooks for components and hooks. The React Compiler diagnostics in
  // the plugin's v7 `recommended` set (refs, immutability, purity, ...) are left
  // off: this repository does not build with React Compiler.
  {
    name: 'rnqnx/react-hooks',
    files: [
      'apps/**/*.{js,jsx,ts,tsx}',
      'packages/**/*.{js,jsx,ts,tsx}',
      'template/**/*.{js,jsx,ts,tsx}',
      ...JSX,
    ],
    plugins: { 'react-hooks': reactHooks },
    rules: {
      'react-hooks/rules-of-hooks': 'error',
      'react-hooks/exhaustive-deps': 'error',
    },
  },

  // Script fragments a C++ host test evaluates in one Hermes global scope. Each
  // fragment reads globals that the host or an earlier fragment defined.
  {
    name: 'rnqnx/host-fixtures',
    files: ['tests/fixtures/js-thread/*.js', 'tests/fixtures/nitro-qt/*.js'],
    languageOptions: {
      sourceType: 'script',
      globals: {
        // Installed by the host runtime.
        nativeModuleProxy: 'readonly',
        RN$registerCallableModule: 'readonly',
        RNQNX_ON_JS: 'readonly',
        recordThread: 'readonly',
        recordChained: 'readonly',
        nativePending: 'readonly',
        nativeRejected: 'readonly',
        nativeVoid: 'readonly',
        // Defined on globalThis by a setup fragment and updated by later ones.
        calls: 'writable',
        microtasks: 'writable',
        resolved: 'writable',
        rejected: 'writable',
        chained: 'writable',
        voidResolved: 'writable',
      },
    },
  },
  {
    name: 'rnqnx/hermes-probe',
    files: ['vnext/probes/hermes/*.js'],
    languageOptions: { sourceType: 'script', globals: { doubler: 'readonly' } },
    // An engine smoke test: `if (1 + 1 !== 2)` is the check, not a mistake.
    rules: { 'no-constant-condition': 'off' },
  },
  // The GPU probe runs under React Native (GpuProbe.native.js) or, on the Linux
  // host, under Node with the `webgpu` package's globals installed on globalThis
  // (host.mjs). Both see the browser WebGPU and animation-frame globals.
  {
    name: 'rnqnx/gpu-probe',
    files: ['vnext/probes/gpu/*.{js,mjs}'],
    languageOptions: { globals: { ...globals.browser } },
  },
  {
    name: 'rnqnx/template-placeholders',
    files: ['template/**/*.{js,jsx,ts,tsx}'],
    // Replaced with the app's name when a project is created from the template.
    languageOptions: { globals: { __APP_NAME__: 'readonly' } },
  },

  // Findings in packages another workstream owns are reported, not failed on.
  {
    name: 'rnqnx/read-only-packages',
    files: READ_ONLY,
    rules: { 'no-regex-spaces': 'warn', 'preserve-caught-error': 'warn' },
  },
  {
    files: READ_ONLY.map((glob) => `${glob}/*.{js,jsx,ts,tsx}`),
    rules: { 'react-hooks/exhaustive-deps': 'warn' },
  },
  {
    files: READ_ONLY.map((glob) => `${glob}/*.{ts,tsx,mts,cts}`),
    rules: { '@typescript-eslint/no-explicit-any': 'warn' },
  },
]);
