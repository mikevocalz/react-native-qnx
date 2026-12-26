import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import {
  copyFile,
  cp,
  lstat,
  mkdir,
  mkdtemp,
  readFile,
  readdir,
  realpath,
  rm,
  writeFile,
} from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { CONSUMER_CONTRACT } from './consumer-contract.mjs';
import { validateAppIdentity } from './prepare-native.mjs';
import { extractTemplate, packVerified, receipt, selectTemplate } from './templates.mjs';

const sourceRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const help = [
  'React Native QNX - create a shared Expo application',
  '  project create --project <NEW-directory> --app-id org.example.notes --name Notes',
  '                 [--component-name main] [--template qnx-router] [--with-marathon]',
  '                 [--packages registry|vendor] [--dry-run]',
  '',
  'QNX is the default target. --with-marathon adds a native Linux/Wayland target.',
  '--template picks a versioned template tarball; the output names its version and hash.',
  '--packages registry depends on the published @rn-qnx packages and CLI; vendor',
  'packs them from this CLI into vendor/. Default: vendor in a source checkout,',
  'registry otherwise. The app gets start, qnx, desktop and prebuild:qnx scripts.',
  'This creates source and, with vendor, locally packed packages. It does not install,',
  'build, deploy, publish, or qualify any native executable.',
].join('\n');

/** @param {unknown} error */
function absent(error) {
  return error instanceof Error && 'code' in error && error.code === 'ENOENT';
}

/** @param {string} file */
async function smallSource(file) {
  const stat = await lstat(file);
  if (!stat.isFile() || stat.isSymbolicLink() || stat.size > 1024 * 1024) {
    throw new Error('Invalid bounded local source file.');
  }
  return readFile(file, 'utf8');
}

/** @param {string} source @param {string} dest @param {{files: number, bytes: number}} budget */
async function copySource(source, dest, budget) {
  const stat = await lstat(source);
  if (stat.isSymbolicLink()) throw new Error('Package source symlinks are not supported.');
  if (stat.isDirectory()) {
    await mkdir(dest, { recursive: true });
    for (const child of (await readdir(source)).sort()) {
      await copySource(path.join(source, child), path.join(dest, child), budget);
    }
    return;
  }
  if (!stat.isFile() || stat.size > 2 * 1024 * 1024) {
    throw new Error('Invalid package source file.');
  }
  budget.files += 1;
  budget.bytes += stat.size;
  if (budget.files > 1024 || budget.bytes > 16 * 1024 * 1024) {
    throw new Error('Package source budget exceeded.');
  }
  await cp(source, dest, { force: false, errorOnExist: true });
}

/** @param {string} output @param {boolean} marathon */
async function packLocalPackages(output, marathon) {
  const names = ['react-native-qnx', 'metro-config-qnx', 'expo-qnx-config-plugins'];
  if (marathon) names.push('react-native-marathon', 'metro-config-marathon');
  else names.push('expo-router-qnx');
  const vendor = path.join(output, 'vendor');
  await mkdir(vendor);
  return packPlatformPackages(names, vendor, output);
}

/**
 * Pack the named @rn-qnx platform packages from this checkout (or the packed
 * CLI, which carries the same sources) into `vendor` with `npm pack`.
 * @param {string[]} names directory names under packages/
 * @param {string} vendor existing directory the archives are written to
 * @param {string} stagingParent directory for the temporary package copies
 */
export async function packPlatformPackages(names, vendor, stagingParent) {
  const staging = await mkdtemp(path.join(stagingParent, '.pack-'));
  /** @type {Record<string, string>} */
  const expected = {
    ...CONSUMER_CONTRACT.packages,
    ...CONSUMER_CONTRACT.routerPackages,
    ...CONSUMER_CONTRACT.marathonPackages,
  };
  /** @type {Record<string, {version: string, file: string, sha256: string}>} */
  const artifacts = {};
  const manifests = new Map();
  try {
    for (const name of names) {
      const manifest = JSON.parse(
        await smallSource(path.join(sourceRoot, 'packages', name, 'package.json'))
      );
      if (manifest.name !== '@rn-qnx/' + name || manifest.version !== expected[manifest.name]) {
        throw new Error('Platform package identity/version drift: ' + name);
      }
      manifests.set(manifest.name, manifest);
    }
    for (const name of names) {
      const packageName = '@rn-qnx/' + name;
      const manifest = structuredClone(manifests.get(packageName));
      const packageDir = path.join(staging, name);
      await mkdir(packageDir);
      const files =
        name === 'expo-qnx-config-plugins'
          ? ['index.js', 'index.d.ts', 'app.plugin.js']
          : name.startsWith('react-native-')
            ? ['index.js', 'Libraries']
            : ['src'];
      if (name === 'expo-router-qnx') files.push('metro.js', 'README.md');
      // expo-modules-core's polyfill entry resolves to expo/polyfill.js here.
      if (name === 'react-native-qnx') files.push('expo', 'src', 'adaptive', 'qt', 'svg');
      if (name === 'metro-config-qnx') files.push('public-entry.js', 'public-entry.d.ts');
      const budget = { files: 0, bytes: 0 };
      for (const file of files) {
        await copySource(
          path.join(sourceRoot, 'packages', name, file),
          path.join(packageDir, file),
          budget
        );
      }
      for (const field of ['dependencies', 'peerDependencies', 'optionalDependencies']) {
        for (const [dependency, version] of Object.entries(manifest[field] ?? {})) {
          if (typeof version === 'string' && version.startsWith('workspace:')) {
            const local = manifests.get(dependency);
            if (!local) throw new Error('Unpacked workspace dependency: ' + dependency);
            manifest[field][dependency] = local.version;
          }
        }
      }
      manifest.files = [...files, 'LICENSE'];
      await writeFile(
        path.join(packageDir, 'package.json'),
        JSON.stringify(manifest, null, 2) + '\n'
      );
      await writeFile(
        path.join(packageDir, 'LICENSE'),
        await smallSource(path.join(sourceRoot, 'LICENSE'))
      );
      const packed = spawnSync(
        'npm',
        ['pack', '--ignore-scripts', '--json', '--pack-destination', vendor],
        {
          cwd: packageDir,
          encoding: 'utf8',
          timeout: 30000,
          killSignal: 'SIGKILL',
          maxBuffer: 2 * 1024 * 1024,
          env: {
            ...process.env,
            npm_config_ignore_scripts: 'true',
            npm_config_audit: 'false',
            npm_config_fund: 'false',
          },
        }
      );
      if (packed.error || packed.status !== 0) {
        throw new Error('Local npm pack failed: ' + (packed.error?.message ?? packed.stderr));
      }
      const file = packedFilename(JSON.parse(packed.stdout));
      const archive = path.join(vendor, file);
      const stat = await lstat(archive);
      if (
        !stat.isFile() ||
        stat.isSymbolicLink() ||
        stat.size < 1 ||
        stat.size > 16 * 1024 * 1024
      ) {
        throw new Error('Invalid packed platform archive.');
      }
      artifacts[packageName] = {
        version: manifest.version,
        file: 'vendor/' + file,
        sha256: createHash('sha256')
          .update(await readFile(archive))
          .digest('hex'),
      };
    }
    return artifacts;
  } finally {
    await rm(staging, { recursive: true, force: true });
  }
}

/**
 * The archive name from `npm pack --json`. npm 11 and earlier print an array of
 * one entry; npm 12 prints an object keyed by package name. Either shape must
 * hold exactly one entry with a plain `.tgz` file name.
 * @param {unknown} info
 * @returns {string}
 */
export function packedFilename(info) {
  const entries = Array.isArray(info)
    ? info
    : info && typeof info === 'object'
      ? Object.values(info)
      : [];
  const file = entries.length === 1 ? entries[0]?.filename : undefined;
  if (typeof file !== 'string' || !/^[a-z0-9.-]+\.tgz$/.test(file)) {
    throw new Error('Unexpected npm archive filename.');
  }
  return file;
}

/** The expo-router starter's Metro config: the QNX config plus the router resolver. */
function routerMetroConfig() {
  return [
    "const path = require('node:path');",
    "const { createRequire } = require('node:module');",
    "const { getQnxMetroConfig } = require('@rn-qnx/metro-config-qnx');",
    "const withPublicEntry = require('@rn-qnx/metro-config-qnx/public-entry');",
    "const { withExpoRouterQnx } = require('@rn-qnx/expo-router-qnx/metro');",
    "const rn = createRequire(require.resolve('react-native/package.json'));",
    'module.exports = withExpoRouterQnx(',
    '  withPublicEntry(getQnxMetroConfig(__dirname, {',
    '    transformer: { unstable_allowRequireContext: true },',
    "    resolver: { extraNodeModules: { '@babel/runtime': path.dirname(rn.resolve('@babel/runtime/package.json')) } },",
    "  }), 'qnx'),",
    "  { routerContext: path.join(__dirname, 'app-ctx.js') }",
    ');',
    '',
  ].join('\n');
}

/**
 * Writes the packed qnx-router template tarball into the new project: a drawer around a tabs
 * group, with the app name and component name filled in.
 * @param {string} destination
 * @param {{ displayName: string, componentName: string }} identity
 * @param {import('./templates.mjs').PackedTemplate} packed
 */
async function writeRouterStarter(destination, identity, packed) {
  const appNameLiteral = JSON.stringify(identity.displayName)
    .replaceAll('\u2028', '\\u2028')
    .replaceAll('\u2029', '\\u2029');
  for (const [relative, data] of extractTemplate(packed)) {
    const target = path.join(destination, ...relative.split('/'));
    await mkdir(path.dirname(target), { recursive: true });
    await writeFile(
      target,
      // __APP_NAME__ is a bare JS expression in the template; it becomes a
      // JSON string literal, so the name stays exact whatever it contains.
      // A replacer function keeps `$&` and friends in a name literal.
      data
        .toString('utf8')
        .replaceAll('__APP_NAME__', () => appNameLiteral)
        .replaceAll('__COMPONENT_NAME__', () => identity.componentName)
    );
  }
}

export const CLI_PACKAGE = '@rn-qnx/react-native-qnx-cli';

/** True when this CLI runs from a react-native-qnx source tree (a clone or a
 * downloaded archive), not from the installed npm package: only the source
 * tree has the workspace root manifest and CMakePresets.json. */
export function isSourceCheckout(root = sourceRoot) {
  try {
    const manifest = JSON.parse(readFileSync(path.join(root, 'package.json'), 'utf8'));
    return (
      manifest.name === 'react-native-qnx-monorepo' &&
      existsSync(path.join(root, 'CMakePresets.json'))
    );
  } catch {
    return false;
  }
}

/** The published @rn-qnx packages a registry-mode app depends on, at the
 * versions of this CLI's consumer contract.
 * @param {boolean} marathon */
export function registryPlatformPackages(marathon) {
  const names = ['react-native-qnx', 'metro-config-qnx', 'expo-qnx-config-plugins'];
  if (marathon) names.push('react-native-marathon', 'metro-config-marathon');
  else names.push('expo-router-qnx');
  /** @type {Record<string, string>} */
  const expected = {
    ...CONSUMER_CONTRACT.packages,
    ...CONSUMER_CONTRACT.routerPackages,
    ...CONSUMER_CONTRACT.marathonPackages,
  };
  return Object.fromEntries(names.map((name) => ['@rn-qnx/' + name, expected['@rn-qnx/' + name]]));
}

/** @param {string} packages */
export function appCliCommand(packages) {
  return packages === 'vendor' && isSourceCheckout()
    ? 'node ' + JSON.stringify(path.join(sourceRoot, 'packages/react-native-qnx-cli/src/bin.mjs'))
    : 'rnqnx';
}

/** The app's Expo-style scripts. A vendor-mode app made from a source
 * checkout calls that checkout's CLI by path, which lasts as long as the
 * checkout. Every other app calls rnqnx: registry apps install it as a
 * devDependency, and vendor apps made from an installed CLI use the rnqnx on
 * PATH (npm install --global), like project add-qnx, never an npx cache path.
 * @param {string[]} platforms @param {string} packages */
export function appScripts(platforms, packages) {
  const rnqnx = appCliCommand(packages);
  /** @type {Record<string, string>} */
  const scripts = { start: 'expo start' };
  for (const platform of platforms) {
    scripts[platform] = `${rnqnx} run ${platform}`;
    scripts[`prebuild:${platform}`] = `${rnqnx} prebuild --platform ${platform}`;
  }
  // The desktop preview serves the qnx bundle.
  if (platforms.includes('qnx')) scripts.desktop = `${rnqnx} run desktop`;
  return scripts;
}

/** @param {string[]} argv */
export async function createProjectMain(argv) {
  const { values, positionals, tokens } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    tokens: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      project: { type: 'string' },
      'app-id': { type: 'string' },
      name: { type: 'string' },
      'component-name': { type: 'string' },
      template: { type: 'string' },
      'with-marathon': { type: 'boolean' },
      packages: { type: 'string' },
      'dry-run': { type: 'boolean' },
    },
  });
  const seen = new Set();
  for (const token of tokens) {
    if (token.kind !== 'option') continue;
    if (seen.has(token.name)) throw new Error('Duplicate option --' + token.name);
    seen.add(token.name);
  }
  if (values.help || argv.length === 0) {
    console.log(help);
    return 0;
  }
  if (positionals.length || !values.project?.trim()) {
    throw new Error('Specify --project with a new directory.');
  }
  if (!['linux', 'darwin'].includes(process.platform)) {
    throw new Error('Local package creation currently supports Linux/macOS.');
  }
  const identity = validateAppIdentity({
    appId: values['app-id'],
    displayName: values.name,
    componentName: values['component-name'] ?? 'main',
  });
  const requested = path.resolve(values.project);
  const parent = await realpath(path.dirname(requested));
  const destination = path.join(parent, path.basename(requested));
  if (/[\x00-\x1f;"$\\]/.test(destination)) {
    throw new Error('Destination contains unsupported native build characters.');
  }
  try {
    await lstat(destination);
    throw new Error('Destination exists; existing applications cannot be overwritten.');
  } catch (error) {
    if (!absent(error)) throw error;
  }
  const marathon = !!values['with-marathon'];
  if (marathon && values.template !== undefined)
    throw new Error(
      '--template does not apply with --with-marathon; that target has one built-in entry.'
    );
  const selected = marathon ? undefined : await selectTemplate('project-create', values.template);
  const packed = selected ? await packVerified(selected.name) : undefined;
  const templateReceipt = packed ? receipt(packed) : null;
  const platforms = marathon ? ['qnx', 'marathon'] : ['qnx'];
  const packages = values.packages ?? (isSourceCheckout() ? 'vendor' : 'registry');
  if (!['registry', 'vendor'].includes(packages))
    throw new Error('Use --packages registry or vendor.');
  if (marathon && packages === 'registry')
    throw new Error(
      'The Marathon packages are not released to npm; create a Marathon app from a source checkout or with --packages vendor.'
    );
  if (values['dry-run']) {
    console.log(
      JSON.stringify(
        {
          action: 'dry-run',
          destination,
          identity,
          platforms,
          packages,
          scripts: appScripts(platforms, packages),
          template: templateReceipt,
          nativeBuildVerified: false,
        },
        null,
        2
      )
    );
    return 0;
  }
  await mkdir(destination, { mode: 0o700 });
  const originalDestination = await lstat(destination);
  try {
    const artifacts = packages === 'vendor' ? await packLocalPackages(destination, marathon) : {};
    const registry = packages === 'registry' ? registryPlatformPackages(marathon) : {};
    const versions = CONSUMER_CONTRACT.packages;
    /** @type {Record<string, string>} */
    const scripts = {
      ...appScripts(platforms, packages),
      'bundle:qnx':
        'metro build index.js --config metro.config.js --platform qnx --dev false --out build/qnx/app.bundle.js',
    };
    if (marathon) {
      scripts['bundle:marathon'] =
        'metro build index.js --config metro.marathon.config.js --platform marathon --dev false --out build/marathon/app.bundle.js';
    }
    const manifest = {
      name: identity.appId.toLowerCase().replaceAll('_', '-'),
      version: '0.0.1',
      private: true,
      main: 'index.js',
      packageManager: CONSUMER_CONTRACT.packageManager,
      engines: { node: '>=26.0.0' },
      scripts,
      dependencies: {
        react: versions.react,
        'react-native': versions['react-native'],
        expo: versions.expo,
        'nitro-core': versions['nitro-core'],
        zustand: '5.1.0',
        ...(marathon
          ? {}
          : Object.fromEntries(
              Object.entries(CONSUMER_CONTRACT.routerPackages).filter(
                ([name]) => name !== '@rn-qnx/expo-router-qnx'
              )
            )),
        ...Object.fromEntries(
          Object.entries(artifacts).map(([name, entry]) => [name, 'file:' + entry.file])
        ),
        ...registry,
      },
      devDependencies: {
        ...(packages === 'registry' ? { [CLI_PACKAGE]: CONSUMER_CONTRACT.cliVersion } : {}),
        metro: versions.metro,
        'metro-config': versions.metro,
        'babel-preset-expo': versions['babel-preset-expo'],
        '@react-native/metro-config': versions['@react-native/metro-config'],
      },
    };
    await writeFile(
      path.join(destination, 'package.json'),
      JSON.stringify(manifest, null, 2) + '\n'
    );
    await writeFile(
      path.join(destination, 'app.json'),
      JSON.stringify(
        {
          expo: {
            name: identity.displayName,
            slug: identity.appId.split('.').pop()?.toLowerCase(),
            icon: './assets/icon.png',
            ...(marathon ? {} : { scheme: identity.appId.split('.').pop()?.toLowerCase() }),
            // Window chrome, initial size, short name and icon are options of
            // this plugin entry; prepare-native and project dev read them back
            // through @expo/config.
            plugins: [
              [
                '@rn-qnx/expo-qnx-config-plugins',
                { window: { controls: 'macos', titleBarStyle: 'default' } },
              ],
            ],
            extra: {
              rnqnx: { appId: identity.appId, componentName: identity.componentName, platforms },
            },
          },
        },
        null,
        2
      ) + '\n'
    );
    // Default icon: a full-bleed 1024x1024 PNG. Replace it with your own; keep
    // corners square because each platform applies its own mask.
    const skillDir = path.join(destination, '.agents', 'skills', 'rnqnx');
    await mkdir(skillDir, { recursive: true });
    await writeFile(
      path.join(skillDir, 'SKILL.md'),
      await smallSource(path.join(sourceRoot, 'template', 'skills', 'rnqnx', 'SKILL.md')),
      { flag: 'wx' }
    );
    const defaultIcon = path.join(sourceRoot, 'template', 'qnx', 'assets', 'icon.png');
    const iconInfo = await lstat(defaultIcon);
    if (!iconInfo.isFile() || iconInfo.isSymbolicLink() || iconInfo.size > 1024 * 1024) {
      throw new Error('Invalid bounded template icon.');
    }
    await mkdir(path.join(destination, 'assets'));
    await copyFile(defaultIcon, path.join(destination, 'assets', 'icon.png'));
    // Carry the reviewed pnpm overrides and applicable patches into the standalone app.
    const workspace = await smallSource(path.join(sourceRoot, 'pnpm-workspace.yaml'));
    const marker = '\noverrides:\n';
    if (workspace.split(marker).length !== 2 || !workspace.includes('\npatchedDependencies:\n')) {
      throw new Error('Platform workspace patch policy changed; review before creating apps.');
    }
    const policy = workspace.slice(workspace.indexOf(marker) + 1);
    const locals = Object.entries(artifacts)
      .map(([name, entry]) => "  '" + name + "': 'file:" + entry.file + "'")
      .join('\n');
    const patches = [...policy.matchAll(/^  [^\n]+: (patches\/[A-Za-z0-9@._-]+\.patch)$/gm)];
    const reviewedPatches = new Set([
      'patches/braces@3.0.3.patch',
      'patches/expo-modules-autolinking@58.1.0.patch',
      'patches/nitro-core@1.0.0-nightly.145.g8bde43445887.patch',
    ]);
    if (
      patches.length !== reviewedPatches.size ||
      new Set(patches.map((match) => match[1])).size !== reviewedPatches.size ||
      patches.some((match) => !reviewedPatches.has(match[1]))
    ) {
      throw new Error('Platform patch inventory drifted; review required.');
    }
    // Only monorepo development tools pull in braces. pnpm rejects unused
    // patches, so exclude that one entry from the generated app's policy.
    const workspaceOnly = 'patches/braces@3.0.3.patch';
    const consumerPolicy = policy
      .split('\n')
      .filter((line) => !line.endsWith(': ' + workspaceOnly))
      .join('\n');
    await writeFile(
      path.join(destination, 'pnpm-workspace.yaml'),
      "packages:\n  - '.'\n\n" +
        consumerPolicy.replace('overrides:\n', 'overrides:\n' + (locals ? locals + '\n' : ''))
    );
    await mkdir(path.join(destination, 'patches'));
    for (const match of patches) {
      if (match[1] === workspaceOnly) continue;
      await writeFile(
        path.join(destination, match[1]),
        await smallSource(path.join(sourceRoot, match[1]))
      );
    }
    if (marathon) {
      await writeFile(
        path.join(destination, 'index.js'),
        [
          "import React from 'react';",
          "import { AppRegistry, View, Text, Pressable, StyleSheet } from 'react-native';",
          "import { create } from 'zustand';",
          'const useStore = create(set => ({ count: 0, increment: () => set(s => ({ count: s.count + 1 })) }));',
          'function App() {',
          '  const count = useStore(s => s.count);',
          '  const increment = useStore(s => s.increment);',
          '  return React.createElement(View, { style: styles.root },',
          "    React.createElement(Text, { style: styles.heading }, 'React Native QNX'),",
          '    React.createElement(Pressable, { onPress: increment },',
          "      React.createElement(Text, null, 'Tap: ' + count)));",
          '}',
          'const styles = StyleSheet.create({ root: { flex: 1, padding: 28 }, heading: { fontSize: 28 } });',
          'AppRegistry.registerComponent(' +
            JSON.stringify(identity.componentName) +
            ', () => App);',
          '',
        ].join('\n')
      );
    } else {
      await writeRouterStarter(
        destination,
        identity,
        /** @type {import('./templates.mjs').PackedTemplate} */ (packed)
      );
      await writeFile(
        path.join(destination, 'template-source.json'),
        JSON.stringify(
          {
            schemaVersion: 1,
            ...templateReceipt,
            source: packages === 'vendor' ? 'local-source-checkout' : 'cli-package',
            published: packages === 'registry',
          },
          null,
          2
        ) + '\n'
      );
    }
    await writeFile(
      path.join(destination, 'babel.config.js'),
      "module.exports = { presets: ['babel-preset-expo'] };\n"
    );
    /** @param {'qnx'|'marathon'} platform */
    const metroConfig = (platform) => {
      const factory = platform === 'qnx' ? 'getQnxMetroConfig' : 'getMarathonMetroConfig';
      return [
        "const path = require('node:path');",
        "const { createRequire } = require('node:module');",
        'const { ' + factory + " } = require('@rn-qnx/metro-config-" + platform + "');",
        "const withPublicEntry = require('@rn-qnx/metro-config-qnx/public-entry');",
        "const rn = createRequire(require.resolve('react-native/package.json'));",
        'module.exports = withPublicEntry(' + factory + '(__dirname, {',
        "  resolver: { extraNodeModules: { '@babel/runtime': path.dirname(rn.resolve('@babel/runtime/package.json')) } },",
        "}), '" + platform + "');",
        '',
      ].join('\n');
    };
    await writeFile(
      path.join(destination, 'metro.config.js'),
      marathon ? metroConfig('qnx') : routerMetroConfig()
    );
    if (marathon) {
      await writeFile(path.join(destination, 'metro.marathon.config.js'), metroConfig('marathon'));
    }
    for (const platform of platforms) {
      await mkdir(path.join(destination, 'build', platform), { recursive: true });
    }
    await writeFile(path.join(destination, '.gitignore'), 'node_modules/\nbuild/\n.pack-*/\n');
    await writeFile(
      path.join(destination, 'platform-packages.json'),
      JSON.stringify(
        packages === 'vendor'
          ? { schemaVersion: 1, source: 'local-source-checkout', artifacts, published: false }
          : { schemaVersion: 1, source: 'npm-registry', packages: registry, published: true },
        null,
        2
      ) + '\n'
    );
    console.log(
      JSON.stringify(
        {
          action: 'created',
          destination,
          identity,
          platforms,
          template: templateReceipt,
          packages,
          archives: Object.keys(artifacts),
          dependenciesInstalled: false,
          nativeBuildVerified: false,
          runtimeVerified: false,
        },
        null,
        2
      )
    );
    return 0;
  } catch (error) {
    // Only delete the uniquely created destination if nobody has replaced it.
    // Caller-created files are never adopted or overwritten.
    const current = await lstat(destination).catch(() => null);
    if (
      current?.ino === originalDestination.ino &&
      current.dev === originalDestination.dev &&
      !current.isSymbolicLink()
    ) {
      await rm(destination, { recursive: true, force: true });
    }
    throw error;
  }
}
