import 'fast-text-encoding';
import { importDevice } from 'react-native-webgpu';
import { Skia } from 'react-native-skia';
import tgpu, { d } from 'typegpu';
import * as THREE from 'three/webgpu';
import { runInterop } from './interop.mjs';

export function runNativeGpuProbe(canvas, signal) {
  return runInterop({
    Skia, importDevice, tgpu, d, THREE, signal,
    context: canvas.getContext('webgpu'),
  });
}
