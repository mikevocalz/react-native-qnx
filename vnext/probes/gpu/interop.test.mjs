import test from 'node:test';
import assert from 'node:assert/strict';
import { runInterop, checkGreen } from './interop.mjs';

// These doubles exercise orchestration only. They cannot run WGSL or prove GPU support.
globalThis.GPUTextureUsage = { RENDER_ATTACHMENT: 16, TEXTURE_BINDING: 4 };
function fixture({ packed = 0xff00ff00, wrongDevice = false, abort = false } = {}) {
  const log = [];
  const mark = name => () => log.push(name);
  const controller = new AbortController();
  const context = { canvas: { width: 128, height: 128 }, present: mark('present') };
  const texture = { createView: () => ({}), destroy: mark('texture') };
  const device = {
    createTexture: () => texture, destroy: mark('device'),
    createShaderModule: () => ({}), createBindGroup: () => ({}),
    createComputePipeline: () => ({ getBindGroupLayout: () => ({}) }),
    createCommandEncoder: () => ({
      beginComputePass: () => ({
        setPipeline() {}, setBindGroup() {}, dispatchWorkgroups: mark('dispatch'), end() {},
      }), finish() {},
    }), queue: { submit: mark('submit') },
  };
  const Skia = {
    gpu: { isAvailable: true, backend: 'Vulkan' },
    Color: x => x, getNativeDevice: () => 42n,
    Surface: { MakeFromGPUTexture(t) {
      assert.equal(t, texture);
      return { getCanvas: () => ({ drawColor: mark('draw') }),
        flush: mark('flush'), dispose: mark('surface') };
    } },
  };
  const tgpu = { initFromDevice(options) {
    assert.equal(options.device, device);
    return { destroy: mark('root'), unwrap: x => x,
      createBuffer: () => ({ $usage: () => ({ async read() {
        if (abort) controller.abort();
        return packed;
      } }) }) };
  } };
  class Resource { dispose() { log.push('release'); } }
  const THREE = {
    WebGPURenderer: class {
      constructor(options) {
        assert.equal(options.device, device);
        this.backend = { isWebGPUBackend: true, device: wrongDevice ? {} : device };
      }
      async init() {} setRenderTarget() {} render() { log.push('render'); }
      async readRenderTargetPixelsAsync() { return new Uint8Array([0, 255, 0, 255]); }
      dispose() { log.push('renderer'); }
    },
    BoxGeometry: Resource, RenderTarget: Resource, MeshBasicMaterial: Resource,
    Mesh: class {}, Scene: class { add() {} },
    PerspectiveCamera: class { position = {}; updateProjectionMatrix() {} },
  };
  return { log, Skia, context, signal: controller.signal, tgpu, THREE, d: { u32: {} },
    importDevice(ptr) { assert.equal(ptr, 42n); return device; } };
}

test('draw, dispatch, render and release in order without destroying device', async () => {
  const f = fixture();
  assert.equal((await runInterop(f)).presentRequested, true);
  assert.deepEqual(f.log, ['draw','flush','dispatch','submit','render','render','present',
    'release','release','release','renderer','surface','texture','root']);
});
for (const [options, reason] of [
  [{ packed: 0 }, /pixel mismatch/], [{ wrongDevice: true }, /shared/], [{ abort: true }, /cancelled/],
]) {
  test(String(reason), async () => {
    const f = fixture(options);
    await assert.rejects(runInterop(f), reason);
    assert.deepEqual(f.log.slice(-3), ['surface','texture','root']);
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
  for (const value of [[], [0,0,0,255], [0,255,0,0], [0,255]]) {
    assert.throws(() => checkGreen(value), /green/);
  }
});
