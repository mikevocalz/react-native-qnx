// Linux host only. Skia CPU raster + explicit upload replaces native Graphite.
// Node Dawn replaces React Native WebGPU. The compute and Three.js stages are real.
import { createCanvas } from '@napi-rs/canvas';
import { create, globals } from 'webgpu';
import tgpu, { d } from 'typegpu';
import * as THREE from 'three/webgpu';
import { runInterop, checkGreen } from './interop.mjs';

Object.assign(globalThis, globals);
globalThis.self = globalThis;
globalThis.requestAnimationFrame = (fn) => setTimeout(() => fn(performance.now()), 16);
globalThis.cancelAnimationFrame = clearTimeout;
const sequence = process.argv.includes('--sequence');
const hashes = new Set();
async function checkFrame(texture) {
  copyPixels(texture);
  await readback.mapAsync(GPUMapMode.READ);
  try {
    const bytes = new Uint8Array(readback.getMappedRange());
    checkGreen(bytes.subarray(8320, 8324));
    if (bytes[1] > 4) throw new Error('Expected black corner outside cube');
    hashes.add(Buffer.from(bytes).toString('base64'));
  } finally {
    readback.unmap();
  }
}
const gles = process.argv.includes('--gles');
const backend = gles ? 'OpenGLES' : 'Vulkan';
navigator.gpu = create([gles ? 'backend=opengles' : 'backend=vulkan']);
const adapter = await navigator.gpu.requestAdapter(gles ? { featureLevel: 'compatibility' } : {});
if (!adapter) throw new Error('Dawn could not open ' + backend);
const device = await adapter.requestDevice();
const errors = [];
device.addEventListener('uncapturederror', (event) => errors.push(event.error.message));
const Skia = {
  gpu: { isAvailable: true, backend },
  getNativeDevice: () => device,
  Color: (value) => value,
  Surface: {
    MakeFromGPUTexture(texture) {
      const ctx = createCanvas(4, 4).getContext('2d');
      return {
        getCanvas: () => ({
          drawColor(color) {
            ctx.fillStyle = color;
            ctx.fillRect(0, 0, 4, 4);
          },
        }),
        flush() {
          device.queue.writeTexture(
            { texture },
            ctx.getImageData(0, 0, 4, 4).data,
            { bytesPerRow: 16 },
            [4, 4]
          );
        },
        dispose() {},
      };
    },
  },
};
let image;
const context = gles
  ? new (await import('react-native-webgpu/lib/module/Offscreen.js')).GPUOffscreenCanvas(
      64,
      64
    ).getContext('webgpu')
  : {
      canvas: { width: 64, height: 64, style: {}, addEventListener() {}, removeEventListener() {} },
      configure({ format, usage }) {
        image?.destroy();
        image = device.createTexture({
          size: [64, 64],
          format,
          usage: usage | GPUTextureUsage.COPY_SRC,
        });
      },
      getCurrentTexture: () => image,
      unconfigure() {},
      present() {
        copyPixels(image);
      },
    };
function copyPixels(texture) {
  const encoder = device.createCommandEncoder();
  encoder.copyTextureToBuffer({ texture }, { buffer: readback, bytesPerRow: 256 }, [64, 64]);
  device.queue.submit([encoder.finish()]);
}
const readback = device.createBuffer({
  size: 16384,
  usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ,
});
try {
  const result = await runInterop({
    Skia,
    importDevice: (value) => value,
    tgpu,
    d,
    THREE,
    context,
    frames: sequence ? 30 : 1,
    capture: sequence ? checkFrame : gles ? copyPixels : undefined,
  });
  if (sequence) {
    if (hashes.size < 2) throw new Error('No change across rotating cube frames');
    console.log(JSON.stringify({ ...result, frames: 30, unique: hashes.size }));
    if (errors.length) throw new Error(errors.join('\n'));
  } else {
    await readback.mapAsync(GPUMapMode.READ);
    const bytes = new Uint8Array(readback.getMappedRange());
    checkGreen(bytes.subarray(8320, 8324));
    if (bytes[1] > 4) throw new Error('Expected black corner outside cube');
    if (errors.length) throw new Error(errors.join('\n'));
    console.log(
      JSON.stringify({
        host: adapter.info.description,
        skia: 'CPU upload',
        ...result,
        corner: Array.from(bytes.slice(0, 4)),
      })
    );
  }
} finally {
  readback.destroy();
  context.unconfigure();
  image?.destroy();
  device.destroy();
  delete navigator.gpu;
}
