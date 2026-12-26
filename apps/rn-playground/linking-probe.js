// SPDX-License-Identifier: MIT
// Deep-link probe for tests/native/linking/LinkingRuntimeTest.cpp: records what
// React Native's public Linking API reports on this host.
import { Linking } from 'react-native';

const probe = {
  initial: undefined,
  events: [],
  rejection: null,
  subscription: null,
  subscribe() {
    probe.subscription = Linking.addEventListener('url', (event) => probe.events.push(event.url));
  },
  unsubscribe() {
    probe.subscription?.remove();
    probe.subscription = null;
  },
};
Linking.getInitialURL().then((url) => {
  probe.initial = url;
});
Linking.openURL('https://example.com').catch((error) => {
  probe.rejection = error.code ?? String(error);
});
probe.subscribe();
globalThis.__rnqnxLinkingProbe = probe;
