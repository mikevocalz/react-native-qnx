# React Native Community CLI commands for QNX

From the platform checkout run `npm pack ./tools/community-cli`. In an existing Expo app with the Community CLI installed, install the resulting archive with `npm install -D /absolute/path/to/rn-qnx-community-cli-plugin-0.1.0.tgz`. The CLI discovers the package's react-native.config.js. Use Node 26 or newer.

```sh
export RNQNX_ROOT=/absolute/path/to/react-native-qnx
npx react-native init-qnx --app-id org.example.Notes --dry-run
npx react-native init-qnx --app-id org.example.Notes
npm install
npx react-native run-qnx --dry-run
npx react-native run-qnx --device "$QNX_DEVICE" --launcher "$QNX_LAUNCHER" --ccache
```

This private plugin invokes the checkout's existing project add-qnx and project run commands. It does not install the SDP, runner or platform source. Use a trusted checkout with dependencies installed and configure Qt, Hermes and SSH as for rnqnx. Do not register these commands twice.

Optional compiler caching uses the existing CCACHE_DIR or an rnqnx directory under the user cache. Enable it on the first CMake configure of each project. Existing CMake build trees retain their launcher settings. Compare `ccache -s` before and after equivalent clean builds. The cache shares compiler outputs only. Run the adapter tests with `node --test tools/community-cli/commands.test.cjs`.
