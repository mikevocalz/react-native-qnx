const Metro = require('metro');
const { getQnxMetroConfig } = require('@rn-qnx/metro-config-qnx');
const config = getQnxMetroConfig(__dirname, {
  projectRoot: __dirname,
  watchFolders: [__dirname],
  maxWorkers: 3,
  resolver: {
    useWatchman: false,
    sourceExts: ['js', 'jsx', 'ts', 'tsx', 'json', 'mjs', 'cjs'],
  },
});
(async () => {
  for (const entry of ['index.js', 'live.js']) {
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
