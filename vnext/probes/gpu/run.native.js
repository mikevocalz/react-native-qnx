import 'fast-text-encoding';
import { importDevice } from 'react-native-webgpu';
import { Skia } from 'react-native-skia';
import tgpu, { d } from 'typegpu';
import * as THREE from 'three/webgpu';
import { runInterop } from './interop.mjs';

export async function runNativeGpuProbe(canvas, signal, size) {
  if (signal?.aborted) throw new Error('GPU run cancelled');
  const context = canvas?.getContext('webgpu');
  if (size && context) {
    context.canvas.width = size.width;
    context.canvas.height = size.height;
  }
  return runInterop({
    Skia,
    importDevice,
    tgpu,
    d,
    THREE,
    signal,
    context,
  });
}
