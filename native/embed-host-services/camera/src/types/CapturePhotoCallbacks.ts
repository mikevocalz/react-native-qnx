// SPDX-License-Identifier: MIT
/** Progress of one {@linkcode CameraPhotoOutput.capturePhotoToFile} call. */
export interface CapturePhotoCallbacks {
  /** The host accepted the shot. */
  onWillBeginCapture?: () => void;
  /** The host took the shot and stored it. */
  onDidCapturePhoto?: () => void;
}
