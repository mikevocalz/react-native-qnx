import test from 'node:test';
import assert from 'node:assert/strict';
import { runInterop, checkGreen, requireGpuBindings } from './interop.mjs';

test('missing GPU installers are named before importing either native package', () => {
  const modules = new Map();
  assert.throws(() => requireGpuBindings(modules), /missing RNSkiaModule, WebGPUModule\./);
  const installer = { install: () => assert.fail('preflight must not install a module') };
  modules.set('RNSkiaModule', installer);
  modules.set('WebGPUModule', { install: false });
  assert.throws(() => requireGpuBindings(modules), /missing WebGPUModule\./);
  modules.set('WebGPUModule', installer);
  assert.doesNotThrow(() => requireGpuBindings(modules));
  modules.delete('RNSkiaModule');
  assert.throws(() => requireGpuBindings(modules), /missing RNSkiaModule\./);
});

// These doubles exercise orchestration only. They cannot run WGSL or prove GPU support.
globalThis.GPUTextureUsage = { RENDER_ATTACHMENT: 16, TEXTURE_BINDING: 4 };
function fixture({
  packed = 0xff00ff00,
  wrongDevice = false,
  abort = false,
  lost = false,
  skip = false,
  failCleanup = false,
} = {}) {
  const log = [];
  const mark = (name) => () => log.push(name);
  const controller = new AbortController();
  const context = { canvas: { width: 128, height: 128 }, present: mark('present') };
  const texture = { createView: () => ({}), destroy: mark('texture') };
  const device = {
    createTexture: () => texture,
    destroy: mark('device'),
    createShaderModule: () => ({}),
    createBindGroup: () => ({}),
    createComputePipeline: () => ({ getBindGroupLayout: () => ({}) }),
    createCommandEncoder: () => ({
      beginComputePass: () => ({
        setPipeline() {},
        setBindGroup() {},
        dispatchWorkgroups: mark('dispatch'),
        end() {},
      }),
      finish() {},
    }),
    queue: { submit: mark('submit') },
  };
  const Skia = {
    gpu: { isAvailable: true, backend: 'Vulkan' },
    Color: (x) => x,
    getNativeDevice: () => 42n,
    Surface: {
      MakeFromGPUTexture(t) {
        assert.equal(t, texture);
        return {
          getCanvas: () => ({ drawColor: mark('draw') }),
          flush: mark('flush'),
          dispose() {
            log.push('surface');
            if (failCleanup) throw new Error('cleanup failed');
          },
        };
      },
    },
  };
  const tgpu = {
    computeFn: () => () => ({
      $uses({ result }) {
        assert.equal(result, 'mutable');
      },
    }),
    initFromDevice(options) {
      assert.equal(options.device, device);
      return {
        destroy: mark('root'),
        unwrap: (x) => x,
        createComputePipeline: () => ({ dispatchWorkgroups: mark('typegpu') }),
        createBuffer: () => ({
          $usage: () => ({
            as: (x) => x,
            async read() {
              if (abort) controller.abort();
              if (lost) Skia.gpu.isAvailable = false;
              return skip ? packed : ~packed >>> 0;
            },
          }),
        }),
      };
    },
  };
  class Resource {
    dispose() {
      log.push('release');
    }
  }
  const THREE = {
    WebGPURenderer: class {
      constructor(options) {
        assert.equal(options.device, device);
        this.backend = { isWebGPUBackend: true, device: wrongDevice ? {} : device };
      }
      async init() {}
      setRenderTarget() {}
      render() {
        log.push('render');
      }
      async readRenderTargetPixelsAsync() {
        return new Uint8Array([0, 255, 0, 255]);
      }
      dispose() {
        log.push('renderer');
      }
    },
    BoxGeometry: Resource,
    RenderTarget: Resource,
    MeshBasicMaterial: Resource,
    Mesh: class {
      rotation = { set: mark('rotate') };
    },
    Scene: class {
      add() {}
    },
    PerspectiveCamera: class {
      position = {};
      updateProjectionMatrix() {}
    },
  };
  return {
    log,
    Skia,
    context,
    signal: controller.signal,
    tgpu,
    THREE,
    d: { u32: {} },
    importDevice(ptr) {
      assert.equal(ptr, 42n);
      return device;
    },
  };
}

test('draw, dispatch, render and release in order without destroying device', async () => {
  const f = fixture();
  assert.equal((await runInterop(f)).presentRequested, true);
  assert.deepEqual(f.log, [
    'draw',
    'flush',
    'dispatch',
    'submit',
    'typegpu',
    'render',
    'render',
    'present',
    'release',
    'release',
    'release',
    'renderer',
    'surface',
    'texture',
    'root',
  ]);
});
for (const [options, reason] of [
  [{ packed: 0 }, /pixel mismatch/],
  [{ skip: true }, /pixel mismatch/],
  [{ lost: true }, /device lost/],
  [{ failCleanup: true, packed: 0 }, /pixel mismatch/],
  [{ wrongDevice: true }, /shared/],
  [{ abort: true }, /cancelled/],
]) {
  test(String(reason), async () => {
    const f = fixture(options);
    await assert.rejects(runInterop(f), reason);
    assert.deepEqual(f.log.slice(-3), ['surface', 'texture', 'root']);
    assert.ok(!f.log.includes('present'));
  });
}
test('missing Vulkan', async () => {
  const f = fixture();
  f.Skia.gpu.backend = 'Metal';
  await assert.rejects(runInterop(f), /Vulkan/);
  assert.deepEqual(f.log, []);
});
test('invalid canvas', async () => {
  await assert.rejects(runInterop({ ...fixture(), context: null }), /canvas/);
});
test('fail on blank, transparent or truncated readback', () => {
  for (const value of [[], [0, 0, 0, 255], [0, 255, 0, 0], [0, 255]]) {
    assert.throws(() => checkGreen(value), /green/);
  }
});

test('offscreen render waits for encoding and does not present', async () => {
  const f = fixture();
  const texture = {};
  f.context.getCurrentTexture = () => texture;
  f.capture = async (value) => {
    await Promise.resolve();
    assert.equal(value, texture);
    assert.ok(!f.log.includes('renderer'));
  };
  assert.equal((await runInterop(f)).presentRequested, false);
  assert.ok(!f.log.includes('present'));
  assert.ok(f.log.includes('renderer'));
});
test('failed readback releases resources without presenting', async () => {
  const f = fixture();
  f.context.getCurrentTexture = () => ({});
  f.capture = async () => {
    throw new Error('encoder failed');
  };
  await assert.rejects(runInterop(f), /encoder failed/);
  assert.deepEqual(f.log.slice(-3), ['surface', 'texture', 'root']);
  assert.ok(!f.log.includes('present'));
});
test('OpenGLES is allowed only for explicit offscreen capture', async () => {
  const f = fixture();
  f.Skia.gpu.backend = 'OpenGLES';
  await assert.rejects(runInterop(f), /Vulkan/);
  f.context.getCurrentTexture = () => ({});
  f.capture = async () => {};
  const result = await runInterop(f);
  assert.equal(result.backend, 'OpenGLES');
  assert.equal(result.presentRequested, false);
});

test('offscreen sequence waits for each frame before rendering again', async () => {
  const f = fixture();
  f.context.getCurrentTexture = () => ({});
  const seen = [];
  await runInterop({
    ...f,
    frames: 30,
    capture: async (_, i) => {
      await Promise.resolve();
      assert.equal(f.log.filter((x) => x === 'rotate').length, i + 1);
      seen.push(i);
    },
  });
  assert.deepEqual(
    seen,
    Array.from({ length: 30 }, (_, i) => i)
  );
  assert.equal(f.log.filter((x) => x === 'renderer').length, 1);
  assert.ok(!f.log.includes('present'));
  for (const frames of [0, 1.5, 31, Infinity]) {
    await assert.rejects(runInterop({ ...f, frames, capture() {} }), /offscreen frames/);
  }
});
test('device loss during a sequence releases resources without another frame', async () => {
  const f = fixture();
  f.context.getCurrentTexture = () => ({});
  await assert.rejects(
    runInterop({
      ...f,
      frames: 3,
      capture() {
        f.Skia.gpu.isAvailable = false;
      },
    }),
    /lost or replaced/
  );
  assert.equal(f.log.filter((x) => x === 'rotate').length, 1);
  assert.equal(f.log.at(-1), 'root');
});
