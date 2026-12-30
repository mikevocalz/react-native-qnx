// Reviewed source baseline, not an assertion of the latest npm versions.
// Keep this aligned with the platform's compatibility change and frozen graph.
export const CONSUMER_CONTRACT = Object.freeze({
  schemaVersion: 1,
  baseline: '43f0692aabea57e0f965b892858811349db8ec5a',
  minimumNodeMajor: 26,
  packageManager: 'pnpm@12.26.0',
  // @rn-qnx/react-native-qnx-cli, the rnqnx command a registry-mode app installs.
  cliVersion: '0.1.0',
  packages: Object.freeze({
    react: '19.3.0',
    'react-native': '0.89.1',
    expo: '59.0.7',
    // Match the runner's existing Nitro ABI and carry its reviewed release
    // receiver-safety patch into standalone native consumers.
    'nitro-core': '1.0.0-nightly.145.g8bde43445887',
    metro: '0.88.2',
    'babel-preset-expo': '59.0.6',
    '@react-native/metro-config': '0.89.1',
    '@rn-qnx/react-native-qnx': '0.1.0',
    '@rn-qnx/metro-config-qnx': '0.1.0',
    // Native configuration (window chrome, short name, icon) comes from this
    // config plugin's entry in app.json.
    '@rn-qnx/expo-qnx-config-plugins': '0.1.0',
  }),
  // The drawer and tabs starter (qnx-only projects) adds these.
  routerPackages: Object.freeze({
    '@rn-qnx/expo-router-qnx': '0.1.0',
    'expo-router': '59.0.7',
    'expo-linking': '59.0.1',
    '@expo/metro-runtime': '59.0.3',
    'expo-status-bar': '59.0.0',
    'react-native-safe-area-context': '5.11.1',
    'react-native-screens': '4.31.0',
    'react-native-drawer-layout': '4.2.14',
    // Pin native peer ABIs to the same reviewed graph as the platform. Otherwise
    // a new consumer silently auto-installs newer Reanimated/Worklets/RNGH.
    'react-native-reanimated': '4.9.0',
    'react-native-worklets': '0.15.0',
    'react-native-gesture-handler': '3.5.1',
    'react-dom': '19.3.0',
  }),
  marathonPackages: Object.freeze({
    '@rn-qnx/react-native-marathon': '0.1.0',
    '@rn-qnx/metro-config-marathon': '0.1.0',
  }),
});
