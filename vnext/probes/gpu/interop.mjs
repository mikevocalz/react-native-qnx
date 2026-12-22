// Bounded diagnostic. The caller owns the canvas and keeps it mounted until settlement.
export function requireGpuBindings(registry) {
  const missing = ['RNSkiaModule', 'WebGPUModule'].filter(
    (name) => typeof registry.get(name)?.install !== 'function'
  );
  if (missing.length) {
    throw new Error(
      'RNQNX_GPU_UNAVAILABLE missing ' +
        missing.join(', ') +
        '. Rebuild with RNQNX_ENABLE_GPU_BINDINGS=ON.'
    );
  }
}

export function checkGreen(pixel) {
  if (
    !pixel ||
    pixel.length < 4 ||
    ![0, 1, 2, 3].every((i) => Number.isInteger(pixel[i]) && pixel[i] >= 0 && pixel[i] <= 255) ||
    pixel[0] > 4 ||
    pixel[1] < 250 ||
    pixel[2] > 4 ||
    pixel[3] < 250
  ) {
    throw new Error('Three.js center pixel was not opaque green');
  }
}

export async function runInterop({
  Skia,
  importDevice,
  tgpu,
  d,
  THREE,
  context,
  signal,
  capture,
  frames = 1,
}) {
  if (!Number.isInteger(frames) || frames < 1 || frames > 30 || (frames > 1 && !capture)) {
    throw new Error('Expected 1–30 offscreen frames or one native presentation');
  }
  const backend = Skia.gpu.backend;
  if (!Skia.gpu.isAvailable || !(backend === 'Vulkan' || (capture && backend === 'OpenGLES'))) {
    throw new Error(Skia.gpu.error || 'Skia Vulkan unavailable');
  }
  if (!context?.canvas?.width || !context.canvas.height || typeof context.present !== 'function') {
    throw new Error('A sized React Native WebGPU canvas is required');
  }
  const pointer = Skia.getNativeDevice();
  const check = () => {
    if (signal?.aborted) throw new Error('GPU run cancelled');
    if (!Skia.gpu.isAvailable || Skia.getNativeDevice() !== pointer) {
      throw new Error('Skia device lost or replaced');
    }
  };
  check();
  const device = importDevice(pointer);
  const root = tgpu.initFromDevice({ device });
  const cleanup = [() => root.destroy()];
  let primaryError;
  let cleanupError;
  let result;
  try {
    const texture = device.createTexture({
      size: [4, 4],
      format: 'rgba8unorm',
      usage:
        GPUTextureUsage.RENDER_ATTACHMENT |
        GPUTextureUsage.TEXTURE_BINDING |
        GPUTextureUsage.COPY_DST,
    });
    cleanup.push(() => texture.destroy());
    const surface = Skia.Surface.MakeFromGPUTexture(texture);
    if (!surface) throw new Error('Graphite texture import failed');
    cleanup.push(() => surface.dispose());
    surface.getCanvas().drawColor(Skia.Color('#00ff00'));
    surface.flush();

    // Use a typed storage buffer and raw WGSL so Metro needs no shader transform.
    const output = root.createBuffer(d.u32, 0).$usage('storage');
    const module = device.createShaderModule({
      code: `
      @group(0) @binding(0) var image: texture_2d<f32>;
      @group(0) @binding(1) var<storage, read_write> result: u32;
      @compute @workgroup_size(1) fn main() {
        result = pack4x8unorm(textureLoad(image, vec2i(1, 1), 0));
      }`,
    });
    const pipeline = device.createComputePipeline({
      layout: 'auto',
      compute: { module, entryPoint: 'main' },
    });
    const group = device.createBindGroup({
      layout: pipeline.getBindGroupLayout(0),
      entries: [
        { binding: 0, resource: texture.createView() },
        { binding: 1, resource: { buffer: root.unwrap(output) } },
      ],
    });
    const encoder = device.createCommandEncoder();
    const pass = encoder.beginComputePass();
    pass.setPipeline(pipeline);
    pass.setBindGroup(0, group);
    pass.dispatchWorkgroups(1);
    pass.end();
    device.queue.submit([encoder.finish()]);
    // Require a second dispatch via TypeGPU. An untouched green value must fail.
    const invert = tgpu.computeFn({ workgroupSize: [1] })('{ result = ~result; }');
    invert.$uses({ result: output.as('mutable') });
    root.createComputePipeline({ compute: invert }).dispatchWorkgroups(1);
    const inverted = await output.read();
    const packed = ~inverted >>> 0;
    check();
    if (packed !== 0xff00ff00) throw new Error('Skia → WebGPU → TypeGPU pixel mismatch');

    const renderer = new THREE.WebGPURenderer({ device, canvas: context.canvas, context });
    cleanup.push(() => renderer.dispose());
    await renderer.init();
    check();
    if (!renderer.backend.isWebGPUBackend || renderer.backend.device !== device) {
      throw new Error('Three.js did not use the shared WebGPU device');
    }
    const target = new THREE.RenderTarget(16, 16, { type: THREE.UnsignedByteType });
    cleanup.push(() => target.dispose());
    const geometry = new THREE.BoxGeometry();
    cleanup.push(() => geometry.dispose());
    const material = new THREE.MeshBasicMaterial({ color: ((packed >>> 8) & 255) << 8 });
    cleanup.push(() => material.dispose());
    const scene = new THREE.Scene();
    const cube = new THREE.Mesh(geometry, material);
    scene.add(cube);
    const camera = new THREE.PerspectiveCamera(50, 1, 0.1, 20);
    camera.position.z = 3;
    renderer.setRenderTarget(target);
    renderer.render(scene, camera);
    const pixel = await renderer.readRenderTargetPixelsAsync(target, 8, 8, 1, 1);
    check();
    checkGreen(pixel);
    renderer.setRenderTarget(null);
    camera.aspect = context.canvas.width / context.canvas.height;
    camera.updateProjectionMatrix();
    // Wait for each consumer before reusing the texture. Keep one renderer
    // and one shared device for the entire sequence.
    for (let index = 0; index < frames; ++index) {
      check();
      if (frames > 1) cube.rotation.set(0.35, (index * Math.PI) / 60, 0.15);
      renderer.render(scene, camera);
      if (capture) {
        await capture(context.getCurrentTexture(), index);
        check();
      } else {
        context.present();
      }
    }
    result = {
      backend,
      packed,
      center: Array.from(pixel.slice(0, 4)),
      presentRequested: !capture,
    };
  } catch (error) {
    primaryError = error;
    throw error;
  } finally {
    // Run every disposer even if one fails. Never destroy the borrowed device.
    let failure;
    for (const release of cleanup.reverse()) {
      try {
        release();
      } catch (error) {
        failure ??= error;
      }
    }
    if (failure && !primaryError) cleanupError = failure;
  }
  // Thrown here, not in `finally`, so it never replaces the primary error.
  if (cleanupError) throw cleanupError;
  return result;
}
