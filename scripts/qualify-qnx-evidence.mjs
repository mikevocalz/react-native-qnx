#!/usr/bin/env node
import { readFile, stat } from 'node:fs/promises';
import { candidateSnapshot } from './qnx-release-dossier.mjs';
import path from 'node:path';
import { qualify, verifyArtifacts } from './lib/qualification.mjs';

const args = process.argv.slice(2);
try {
  const requireComplete = args.includes('--require-complete');
  const matchCheckout = args.includes('--match-checkout');
  const files = args.filter((arg) => arg !== '--require-complete' && arg !== '--match-checkout');
  if (
    files.length !== 1 ||
    files[0].startsWith('-') ||
    args.length !== 1 + Number(requireComplete) + Number(matchCheckout)
  ) {
    throw new Error(
      'Usage: node scripts/qualify-qnx-evidence.mjs <capture.json> [--require-complete] [--match-checkout]'
    );
  }
  const input = path.resolve(files[0]);
  const size = await stat(input);
  if (!size.isFile() || size.size > 4 * 1024 * 1024) {
    throw new Error('Capture JSON must be a file of at most 4 MiB.');
  }
  const document = JSON.parse(await readFile(input, 'utf8'));
  const report = qualify(document);
  if (matchCheckout) {
    const snapshot = candidateSnapshot(process.cwd());
    if (snapshot.commit !== report.provenance.sourceCommit)
      throw new Error('Capture sourceCommit does not match checked-out HEAD.');
    const lock = snapshot.sources.find((source) => source.path === 'pnpm-lock.yaml');
    if (!lock || lock.sha256 !== report.provenance.lockfileSha256)
      throw new Error('Capture lockfileSha256 does not match committed pnpm-lock.yaml.');
  }
  const integrity = await verifyArtifacts(document, path.dirname(input));
  console.log(
    JSON.stringify({ ...report, integrity, checkoutMatched: matchCheckout ? true : null }, null, 2)
  );
  process.exitCode = requireComplete && !report.captureComplete ? 2 : 0;
} catch (error) {
  console.error(`rnqnx qualification: ${error instanceof Error ? error.message : error}`);
  process.exitCode = 1;
}
