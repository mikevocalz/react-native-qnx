// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { ListenerSubscription } from '../types/ListenerSubscription';
import type { MediaCommand } from '../types/MediaCommand';

/**
 * The host's hardware controls as named commands and wheel steps. The host
 * sends a control to the app on screen only, and does its own default with a
 * control the app has no listener for.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridMediaInput', include: '"HybridMediaInput.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridMediaInput', include: '"HybridMediaInput.hpp"' },
})
export declare class MediaInput extends HybridObject {
  constructor();

  readonly hasWheel: boolean;
  readonly hasShutterButton: boolean;
  /** Positive steps turn clockwise. */
  addOnWheelListener(onWheel: (steps: number) => void): ListenerSubscription;
  addOnCommandListener(onCommand: (command: MediaCommand) => void): ListenerSubscription;
}

export * from '#nitro/MediaInput';
