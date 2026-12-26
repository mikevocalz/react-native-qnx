---
name: rnqnx
description: Use when installing, bundling, running, or diagnosing this React Native QNX app with pnpm and the rnqnx CLI.
---

# Run the generated app

Start at the app root. Read `package.json` and `app.json` for the available
scripts, platform names and registered component. Use the generated scripts
so the app selects its own CLI, including the checkout path when present.

1. Run `pnpm install`. Keep the reviewed patches and local vendor archives.
   If a lockfile already exists, use `pnpm install --frozen-lockfile`.
2. Run `pnpm run bundle:qnx` to check Metro resolution without a board.
   If that fails, report the first unresolved import and the entry file.
3. For a desktop preview, use `pnpm run desktop` only if that script exists.
   A desktop preview verifies host behavior only.
4. Before `pnpm run qnx`, confirm the intended board and permission to deploy.
   Use `pnpm run qnx --help` to check the installed CLI's options. If the
   runner refuses the app, compare its React Native and Nitro versions with
   the app's installed versions. Use a matching runner and keep the version
   checks enabled.

For dual projects, use `pnpm run bundle:marathon` to check the Marathon bundle
separately. Record the command, target and observed result for each check.
Never include private keys or credentials in logs.
