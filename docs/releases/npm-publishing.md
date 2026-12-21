# Publishing the @rn-qnx packages to npm

Nothing is published yet. This is the procedure, and it needs the owner's yes
each time.

## What a release publishes

`node scripts/release-pack.mjs --out <dir>` packs exactly the packages below,
in this order, and writes `release.json` with each name, version, archive and
SHA-256:

1. `@rn-qnx/react-native-qnx`
2. `@rn-qnx/metro-config-qnx`
3. `@rn-qnx/expo-qnx-config-plugins`
4. `@rn-qnx/expo-router-qnx`
5. `@rn-qnx/react-native-qnx-cli` (the `rnqnx` command, packed by `scripts/pack-cli.mjs`)
6. `@rn-qnx/create-app` (`npm create @rn-qnx/app`)

The Marathon packages stay out while that scope is frozen
([release units](release-units.json)); `rnqnx create --with-marathon` needs
`--packages vendor` until then.

They share one version, which must equal the versions in
`packages/react-native-qnx-cli/src/consumer-contract.mjs`; the script refuses
to pack otherwise. No archive holds a QNX SDP file, a Qt binary or a runner.

## One-time setup (owner)

1. Create the `rn-qnx` organization on npm ([docs](https://docs.npmjs.com/creating-an-organization)).
2. For each package, add a Trusted Publisher for GitHub Actions: repository
   `mikevocalz/react-native-qnx`, workflow `npm-publish.yml`, environment
   `npm-publish` ([docs](https://docs.npmjs.com/trusted-publishers)). A first
   publish of a new package name may need a token instead; see npm's docs.
3. In GitHub, create the `npm-publish` environment with a required reviewer.

## Each release

1. On a branch: `pnpm version-packages` (Changesets bumps the versions and
   changelogs, then syncs the consumer contract and the lockfile). Review and
   merge.
2. Run the **npm publish** workflow with `dry_run` on. It tests, packs, checks
   each archive against `release.json` and runs `npm publish --dry-run`.
3. Run it again with `dry_run` off and the dist-tag (`next` until v1), and
   approve the `npm-publish` environment.

Each package is published with `--provenance`, so npm shows the workflow run
that built it ([provenance docs](https://docs.npmjs.com/generating-provenance-statements)).
