// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CameraSessionConnection } from '../types/CameraSessionConnection';
import type { CameraController } from './CameraController.nitro';

/**
 * Holds the host's camera open between {@linkcode CameraSession.start} and
 * {@linkcode CameraSession.stop}.
 */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class CameraSession extends HybridObject {
  readonly isRunning: boolean;
  /**
   * Connects one camera to its outputs and replaces the previous
   * configuration. Rejects with `device/none` when the host has no camera
   * facing that way, and `session/start-failed` for more than one connection.
   */
  configure(connections: CameraSessionConnection[]): Promise<CameraController[]>;
  /**
   * Rejects with `session/start-failed` before `configure`, `device/none`,
   * `device/busy`, `r1/too-hot`, `r1/too-cold` or `r1/quarantined`.
   */
  start(): Promise<void>;
  /** Resolves when the camera is released. Does nothing on a stopped session. */
  stop(): Promise<void>;
}

export * from '#nitro/CameraSession';
