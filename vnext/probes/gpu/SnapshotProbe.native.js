// Diagnostic only. Use the existing Fabric Image → Qt Quick path for a
// bounded capture while a QNX WebGPU swapchain is unavailable.
import 'fast-text-encoding';
import React, { useEffect, useMemo } from 'react';
import { useStore } from 'zustand';
import { createStore } from 'zustand/vanilla';
import { Image, Text, View } from 'react-native';
import { GPUOffscreenCanvas, importDevice } from 'react-native-webgpu';
import { ImageFormat, Skia, useGpu } from 'react-native-skia';
import tgpu, { d } from 'typegpu';
import * as THREE from 'three/webgpu';
import { runInterop } from './interop.mjs';

async function snapshot(signal, display) {
  const canvas = new GPUOffscreenCanvas(256, 256);
  const context = canvas.getContext('webgpu');
  let uri;
  try {
    const result = await runInterop({
      Skia,
      importDevice,
      tgpu,
      d,
      THREE,
      context,
      signal,
      frames: display ? 30 : 1,
      capture: async (texture, index) => {
        const image = Skia.Image.MakeFromGPUTexture(texture);
        try {
          const png = await image.encodeToBase64(ImageFormat.PNG);
          if (!png?.startsWith('iVBORw0KGgo')) throw new Error('Invalid Skia PNG');
          uri = 'data:image/png;base64,' + png;
        } finally {
          image.dispose();
        }
        if (display) await display(uri, index);
      },
    });
    return { uri, result };
  } finally {
    context?.unconfigure();
  }
}

export default function SnapshotProbe({ animate = false }) {
  const gpu = useGpu();
  const store = useMemo(() => createStore(() => ({ frame: null, status: 'Starting GPU' })), []);
  const frame = useStore(store, (state) => state.frame);
  const setFrame = (frame) => store.setState({ frame });
  const status = useStore(store, (state) => state.status);
  const setStatus = (status) => store.setState({ status });
  useEffect(() => {
    setFrame(null);
    if (!gpu.isAvailable || !['Vulkan', 'OpenGLES'].includes(gpu.backend)) {
      setStatus(gpu.error || 'Skia Vulkan or OpenGLES unavailable');
      return;
    }
    const controller = new AbortController();
    const { signal } = controller;
    const fail = (error) => {
      if (signal.aborted) return;
      controller.abort();
      setFrame(null);
      setStatus(String(error));
    };
    const timer = setTimeout(() => fail('Snapshot timed out'), 15000);
    gpu.lost?.then(() => fail('GPU device lost'), fail);
    setStatus('Rendering snapshot');
    const display = (uri, index) =>
      new Promise((resolve, reject) => {
        const abort = () => reject(new Error('Sequence cancelled'));
        if (signal.aborted) return abort();
        signal.addEventListener('abort', abort, { once: true });
        const finish = (success) => {
          signal.removeEventListener('abort', abort);
          if (signal.aborted) return;
          if (!success) return reject(new Error('Qt image decode failed'));
          setStatus('Decoded frame ' + (index + 1) + '/30');
          resolve();
        };
        setFrame({ uri, index, finish });
      });
    snapshot(signal, animate ? display : undefined)
      .then((value) => {
        if (!signal.aborted) {
          if (animate) {
            setStatus('Decoded 30 frames');
            console.log('RNQNX_GPU_SEQUENCE', JSON.stringify(value.result));
            return;
          }
          setStatus('Decoding Skia image');
          setFrame({ ...value, signal });
        }
      }, fail)
      .finally(() => clearTimeout(timer));
    return () => {
      controller.abort();
      clearTimeout(timer);
    };
  }, [gpu, animate]);
  return (
    <View
      style={{
        flex: 1,
        backgroundColor: '#101217',
        alignItems: 'center',
        justifyContent: 'center',
      }}
    >
      {frame && (
        <Image
          key={frame.index}
          style={{ width: 256, height: 256 }}
          source={{ uri: frame.uri }}
          onLoad={() => {
            if (frame.finish) return frame.finish(true);
            if (frame.signal.aborted) return;
            setStatus('Snapshot loaded');
            console.log('RNQNX_GPU_SNAPSHOT', JSON.stringify(frame.result));
          }}
          onError={() => {
            if (frame.finish) return frame.finish(false);
            if (!frame.signal.aborted) setStatus('Qt image decode failed');
          }}
        />
      )}
      <Text style={{ color: '#fff' }}>{status}</Text>
    </View>
  );
}
