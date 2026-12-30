// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { ListenerSubscription } from '../types/ListenerSubscription';
import type { R1CameraStatusSnapshot } from '../types/R1CameraStatusSnapshot';

/** The state of the host's camera, in the Rabbit R1's terms. */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridR1CameraStatus', include: '"HybridR1CameraStatus.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridR1CameraStatus', include: '"HybridR1CameraStatus.hpp"' },
})
export declare class R1CameraStatus extends HybridObject {
  constructor();

  /** False on every host that is not a Rabbit R1. */
  readonly isR1: boolean;
  /** Reports `unavailable` when the host lends no camera. */
  getSnapshot(): R1CameraStatusSnapshot;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: R1CameraStatusSnapshot) => void): ListenerSubscription;
}

export * from '#nitro/R1CameraStatus';
