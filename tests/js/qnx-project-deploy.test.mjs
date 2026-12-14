import assert from 'node:assert/strict';
import { mkdtemp, readFile, writeFile, mkdir, rm, symlink, realpath } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import {
  deployProject,
  deploymentPlan,
} from '../../packages/react-native-qnx-cli/src/project-deploy.mjs';
import { ICON_SIZES } from '../../packages/react-native-qnx-cli/src/app-identity.mjs';

const base = { device: 'user@host', remoteDir: '/tmp/new' };
for (const remoteDir of ['/', 'relative', '/tmp/..', '/a/./b', '/a;exit', '/a b', '/a\n']) {
  assert.throws(() => deploymentPlan({ ...base, remoteDir }), /remote-dir/);
}
assert.throws(() => deploymentPlan({ ...base, runtime: 'runner' }), /launcher/);
assert.throws(() => deploymentPlan({ ...base, device: '-V@host' }), /device/);
assert.throws(() => deploymentPlan({ ...base, launcher: '/run;exit' }), /launcher/);

if (process.platform !== 'win32') {
  const root = await realpath(await mkdtemp(path.join(os.tmpdir(), 'rnqnx-deploy-')));
  const oldPath = process.env.PATH;
  try {
    // Run the actual SSH argument vector through a local POSIX shell. No network.
    await writeFile(
      root + '/ssh',
      `#!/bin/sh
test "$1" = "-o" && test "$2" = "BatchMode=yes" && test "$5" = "--" && test "$6" = "user@host" || exit 9
exec sh -c "$7"
`,
      { mode: 0o700 }
    );
    process.env.PATH = root + ':' + oldPath;
    const launcher = root + '/runner';
    const script = '#!/bin/sh\nprintf "%s\\n" "$@" > args\nexec sleep 3\n';
    await writeFile(launcher, script, { mode: 0o700 });
    const bundle = root + '/app.bundle.hbc';
    const bytes = Buffer.from([0, 255, 8, 32, 9, 0]);
    await writeFile(bundle, bytes);
    await writeFile(root + '/rnqnx-app.json', '{}');
    const target = { ...base, remoteDir: root + '/prebuilt', launcher, runtime: 'descriptor' };
    await deployProject(target, { root, bundle });
    const dir = target.remoteDir;
    assert.deepEqual(await readFile(dir + '/app.bundle.js'), bytes);
    assert.equal(await readFile(dir + '/rnqnx-app.json', 'utf8'), '{}');
    assert.equal(
      await readFile(dir + '/args', 'utf8'),
      '--replace\n--bundle\n' +
        dir +
        '/app.bundle.js\n--app-requirements\n' +
        dir +
        '/rnqnx-app.json\n'
    );
    await assert.rejects(deployProject(target, { root, bundle }), /ssh failed/);
    await mkdir(root + '/icons');
    for (const size of ICON_SIZES) await writeFile(root + '/icons/icon-' + size + '.png', 'icon');
    const native = { ...base, remoteDir: root + '/native' };
    await deployProject(native, { root, bundle, executable: launcher });
    assert.equal(await readFile(native.remoteDir + '/args', 'utf8'), '--replace\n');
    assert.equal(await readFile(native.remoteDir + '/icons/icon-512.png', 'utf8'), 'icon');
    const commands = [];
    await assert.rejects(
      deployProject(target, { root, bundle }, async (args) => {
        commands.push(args);
        if (commands.length === 2) throw new Error('short transfer');
      }),
      /short transfer/
    );
    assert.equal(commands.length, 2);
    await symlink(bundle, root + '/link');
    await assert.rejects(
      deployProject(target, { root, bundle: root + '/link' }),
      /Unexpected deployment path/
    );
    await writeFile(launcher, '#!/bin/sh\nexit 7\n');
    await assert.rejects(
      deployProject({ ...target, remoteDir: root + '/failure' }, { root, bundle }),
      /ssh failed/
    );
  } finally {
    process.env.PATH = oldPath;
    await rm(root, { recursive: true, force: true });
  }
}
console.log('QNX project deployment host checks passed');
