// Type-level contract tests for the Node-side declarations: the Metro
// configuration packages and the Marathon override package. Kept apart from
// public-api.ts because Node's and React Native's global types conflict.
import type withPublicEntry from '../../packages/metro-config-qnx/public-entry';
import type * as MetroQnx from '../../packages/metro-config-qnx/src/index';
import type * as MetroMarathon from '../../packages/metro-config-marathon/src/index';
import type * as Marathon from '../../packages/react-native-marathon';

type Expect<T extends true> = T;
type Equal<A, B> =
  (<T>() => T extends A ? 1 : 2) extends <T>() => T extends B ? 1 : 2 ? true : false;

export type QnxPlatformLiteral = Expect<Equal<typeof MetroQnx.QNX_PLATFORM, 'qnx'>>;
export type MarathonPlatformLiteral = Expect<
  Equal<typeof MetroMarathon.MARATHON_PLATFORM, 'marathon'>
>;
export type PublicEntryPlatforms = Expect<
  Equal<Parameters<typeof withPublicEntry>[1], 'qnx' | 'marathon' | undefined>
>;
export type MarathonOverridesRoot = Expect<Equal<typeof Marathon.OVERRIDES_ROOT, string>>;

// metro-config resolves only beside the packages that depend on it, so its
// types are taken from public-entry.d.ts, which accepts and returns InputConfigT.
type InputConfigT = Parameters<typeof withPublicEntry>[0];

export type PublicEntryReturnsConfig = Expect<
  Equal<ReturnType<typeof withPublicEntry>, InputConfigT>
>;
export type QnxConfigParameters = Expect<
  Equal<
    Parameters<typeof MetroQnx.getQnxMetroConfig>,
    [projectRoot: string, overrides?: InputConfigT | undefined]
  >
>;
export type MarathonConfigMatchesQnx = Expect<
  Equal<typeof MetroMarathon.getMarathonMetroConfig, typeof MetroQnx.getQnxMetroConfig>
>;
// Both override roots default to the installed packages' Libraries/ directories.
export type MarathonResolverDefaults = Expect<
  Equal<
    Parameters<typeof MetroMarathon.createMarathonResolveRequest>,
    [marathonOverridesRoot?: string | undefined, qnxOverridesRoot?: string | undefined]
  >
>;
