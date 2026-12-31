// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CameraDevice } from './CameraDevice.nitro';

/** The camera one {@linkcode CameraSession.configure} connection bound. */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class CameraController extends HybridObject {
  readonly device: CameraDevice;
  /** True while the session that returned this controller still uses it. */
  readonly isConnected: boolean;
}

export * from '#nitro/CameraController';
