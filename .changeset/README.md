# Changesets

Every pull request that changes a published package adds a changeset:

```bash
pnpm changeset
```

The published packages are versioned together (one version for all of them),
because the CLI writes that version into every app it creates. They are listed
under `fixed` in [config.json](./config.json) and in `PLATFORM_PACKAGES` in
[scripts/release-pack.mjs](../scripts/release-pack.mjs).

To cut a release, run `pnpm version-packages` on a branch, review the
per-package `CHANGELOG.md` files, merge, then start the
[npm publish workflow](../.github/workflows/npm-publish.yml). See
[docs/releases/npm-publishing.md](../docs/releases/npm-publishing.md).

Changesets docs: https://github.com/changesets/changesets/blob/main/docs/intro-to-using-changesets.md
