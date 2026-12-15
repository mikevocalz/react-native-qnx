const Metro = require('metro');
const { getDefaultConfig, mergeConfig } = require('@react-native/metro-config');
const config = mergeConfig(getDefaultConfig(__dirname), {
  projectRoot: __dirname,
  watchFolders: [__dirname],
  maxWorkers: 3,
  resolver: {
    platforms: ['qnx', 'native', 'ios', 'android'],
    sourceExts: ['js', 'jsx', 'ts', 'tsx', 'json', 'mjs', 'cjs'],
  },
});
(async () => {
  for (const entry of ['index.js', 'GpuProbe.native.js']) {
    const result = await Metro.runBuild(config, {
      entry,
      dev: false,
      minify: false,
      platform: 'qnx',
      out: entry + '.bundle',
    });
    console.log(entry, result.code.length);
  }
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
