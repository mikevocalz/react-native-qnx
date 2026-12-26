#!/usr/bin/env node
import { main } from './cli.mjs';
import { projectMain } from './project.mjs';
import { doctorMain } from './doctor.mjs';
import { prepareNativeMain } from './prepare-native.mjs';
import { createProjectMain } from './create-project.mjs';
import { buildNativeMain } from './build-native.mjs';
import { desktopEntryMain } from './desktop-entry.mjs';
import { marathonEntryMain } from './marathon-entry.mjs';
import { addQnxMain } from './add-qnx.mjs';
import { runMain } from './run.mjs';
import { devMain, startMain } from './dev-server.mjs';
import { runnerMain } from './runner.mjs';
import { devicesMain } from './devices.mjs';
import { analyzeMain } from './analyze.mjs';
import { marathonMain } from '../../qnx-devtools/src/marathon.mjs';
import { expoCreateMain, expoRunMain, expoStartMain, prebuildMain } from './expo-commands.mjs';

// Preserve the existing root environment doctor unless this mode is explicit.
const targetRuntimeDoctor =
  process.argv[2] === 'doctor' &&
  process.argv
    .slice(3)
    .some((arg) => arg === '--target-runtime-report' || arg.startsWith('--target-runtime-report='));

try {
  const args = process.argv.slice(2);
  if (targetRuntimeDoctor) process.exitCode = await doctorMain(args.slice(1));
  else if (args[0] === 'project' && args[1] === 'doctor')
    process.exitCode = await doctorMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'build-native')
    process.exitCode = await buildNativeMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'create')
    process.exitCode = await createProjectMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'add-qnx')
    process.exitCode = await addQnxMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'run')
    process.exitCode = await runMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'start')
    process.exitCode = await startMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'dev')
    process.exitCode = await devMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'prepare-native')
    process.exitCode = await prepareNativeMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'desktop-entry')
    process.exitCode = await desktopEntryMain(args.slice(2));
  else if (args[0] === 'project' && args[1] === 'marathon-entry')
    process.exitCode = await marathonEntryMain(args.slice(2));
  else if (args[0] === 'prebuild') process.exitCode = await prebuildMain(args.slice(1));
  else if (args[0] === 'run') process.exitCode = await expoRunMain(args.slice(1));
  else if (args[0] === 'run:desktop')
    process.exitCode = await expoRunMain(['desktop', ...args.slice(1)]);
  else if (args[0] === 'run:qnx' || args[0] === 'run:marathon')
    process.exitCode = await expoRunMain(args.slice(1), args[0].slice(4));
  else if (args[0] === 'start') process.exitCode = await expoStartMain(args.slice(1));
  else if (args[0] === 'create') process.exitCode = await expoCreateMain(args.slice(1));
  else if (args[0] === 'devices') process.exitCode = await devicesMain(args.slice(1));
  else if (args[0] === 'analyze') process.exitCode = await analyzeMain(args.slice(1));
  else if (args[0] === 'runner') process.exitCode = await runnerMain(args.slice(1));
  else if (args[0] === 'marathon') process.exitCode = await marathonMain(args.slice(1));
  else if (args[0] === 'project') process.exitCode = await projectMain(args.slice(1));
  else process.exitCode = await main(args);
  if (args.length === 0 || args[0] === '--help' || args[0] === '-h') {
    console.log('\nApp commands (each has --help), the QNX side of npx expo ...:');
    console.log(
      '  rnqnx create <dir>                      Create an Expo app (npm create @rn-qnx/app)'
    );
    console.log(
      '  rnqnx prebuild [--platform qnx]         Generate build/qnx from the Expo config'
    );
    console.log(
      '  rnqnx run qnx --device <user@host>      Run on a board with Fast Refresh (run:qnx)'
    );
    console.log(
      '  rnqnx run desktop                       Preview on this computer; no board or SDP'
    );
    console.log('  rnqnx start                             Metro with Fast Refresh');
    console.log('  rnqnx devices                           Save boards by name; list, check, use');
    console.log('\nMore commands (each has --help):');
    console.log('  pnpm qnx project --help                 Bundle an app outside this checkout');
    console.log('  pnpm qnx project create --help          Create a shared Expo app');
    console.log('  pnpm qnx project add-qnx --help         Add QNX to an existing Expo app');
    console.log('  pnpm qnx project run --help             Build, deploy and launch');
    console.log(
      '  pnpm qnx project start --help           Metro with Fast Refresh for a dev build'
    );
    console.log(
      '  pnpm qnx project dev --help             Metro + launch the dev build on a board'
    );
    console.log('  pnpm qnx project prepare-native --help  Configure a native application');
    console.log('  pnpm qnx project build-native --help    Build a native consumer application');
    console.log('  pnpm qnx project desktop-entry --help   Write the QNX desktop launcher tile');
    console.log('  pnpm qnx project marathon-entry --help  Write the Marathon launcher entry');
    console.log('  pnpm qnx project doctor --help          Check a consumer project');
    console.log(
      '  pnpm qnx doctor --target-runtime-report <file> [--verbose]  Check supplied QNX observations'
    );
    console.log('  pnpm qnx marathon --help                Marathon development client');
    console.log('  pnpm qnx analyze --help                 Does the stock runner load this app?');
    console.log('  pnpm qnx runner --help                  Download a prebuilt development runner');
  }
} catch (error) {
  console.error(`rnqnx: ${error instanceof Error ? error.message : error}`);
  process.exitCode =
    targetRuntimeDoctor || (process.argv[2] === 'project' && process.argv[3] === 'doctor') ? 2 : 1;
}
