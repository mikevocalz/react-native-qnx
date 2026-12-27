'use strict';

const { spawnSync } = require('node:child_process');
const { existsSync } = require('node:fs');
const { homedir } = require('node:os');
const path = require('node:path');

const init = [
  ['app-id <id>', 'Reverse DNS application ID'],
  ['component-name <name>', 'Registered React Native component'],
];
const run = [
  ['device <user@host>', 'QNX SSH destination'],
  ['launcher <path>', 'Remote launcher script'],
  ['runtime <file>', 'Runner compatibility manifest'],
  ['identity <file>', 'SSH identity'],
  ['known-hosts <file>', 'SSH known hosts file'],
  ['identity-tool <path>', 'Native identity tool'],
  ['ccache', 'Share native compiler results across fresh QNX builds'],
];

function command(name, action, description, flags) {
  const entries = [...flags, ['dry-run', 'Print the plan without deploying']];
  return {
    name,
    description,
    options: entries.map(([flag, help]) => ({ name: '--' + flag, description: help })),
    func(_argv, config, options) {
      const root = process.env.RNQNX_ROOT || path.resolve(__dirname, '../..');
      if (!path.isAbsolute(root)) throw new Error('RNQNX_ROOT must be an absolute path.');
      const bin = path.join(root, 'packages/react-native-qnx-cli/src/bin.mjs');
      if (!existsSync(bin)) throw new Error('Set RNQNX_ROOT to the React Native QNX checkout.');
      const args = [bin, 'project', action, '--project', config.root];
      const env = { ...process.env };
      for (const [flag] of entries) {
        const [key, operand] = flag.split(' ');
        const value = options[key.replace(/-([a-z])/g, (_, c) => c.toUpperCase())];
        if (value == null || value === false) continue;
        if (key === 'ccache') {
          const cache = env.XDG_CACHE_HOME || path.join(homedir(), '.cache');
          env.CCACHE_DIR ||= path.join(cache, 'rnqnx', 'ccache');
          if (!path.isAbsolute(env.CCACHE_DIR)) throw new Error('Use an absolute cache directory.');
          env.CCACHE_COMPILERCHECK = 'content';
          env.CMAKE_C_COMPILER_LAUNCHER = 'ccache';
          env.CMAKE_CXX_COMPILER_LAUNCHER = 'ccache';
          if (
            !options.dryRun &&
            spawnSync('ccache', ['--version'], { stdio: 'ignore' }).status !== 0
          )
            throw new Error('Install ccache before using --ccache.');
        } else {
          args.push('--' + key);
          if (operand) args.push(value);
        }
      }
      const result = spawnSync(process.execPath, args, { cwd: config.root, env, stdio: 'inherit' });
      if (result.error) throw result.error;
      if (result.status !== 0)
        throw new Error(name + ' failed (' + (result.signal || result.status) + ')');
    },
  };
}

module.exports = {
  commands: [
    command('init-qnx', 'add-qnx', 'Add QNX support to an existing Expo project', init),
    command('run-qnx', 'run', 'Build and launch the QNX project', run),
  ],
};
