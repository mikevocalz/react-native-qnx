# React Native QNX CLI

Use Node 26 and the workspace version of pnpm. From the repository root,
run `pnpm qnx --help`. The commands below use the checkout's CLI.

```sh
pnpm qnx create ../notes
cd ../notes
pnpm install
pnpm prebuild:qnx
```

For an existing Expo project, preview the changes from the repository root.

```sh
pnpm qnx project add-qnx --project ../notes --app-id org.example.notes --dry-run
```

Repeat without `--dry-run` after reviewing the plan. Install dependencies in
the app. Keep its custom `start` command and use `pnpm qnx` there to run on
a configured board. Inside this repository, `pnpm qnx` invokes the CLI itself.

Check `pnpm qnx runner list` from the repository before fetching a runner.
Match React Native and Nitro exactly. A successful prebuild confirms local
generation only. Verify the rendered app on the board separately.

See [app commands](../../docs/getting-started/cli-commands.md),
[existing Expo apps](../../docs/getting-started/expo-add-to-existing.md)
and [DevTools](../../docs/getting-started/devtools.md).
