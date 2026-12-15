import React, { useEffect, useRef, useState } from 'react';
import { PixelRatio, Text, View } from 'react-native';
import { Canvas } from 'react-native-webgpu';
import { useGpu } from 'react-native-skia';
import { runNativeGpuProbe } from './run.native';

// Mount in a diagnostic route with a bounded parent. Changing dimensions or
// replacing the Skia device retires the old canvas before starting the next run.
export default function GpuProbe() {
  const gpu = useGpu();
  const [size, setSize] = useState(null);
  const [generation, setGeneration] = useState(0);
  useEffect(() => {
    let active = true;
    const onLoss = () => {
      if (active) setGeneration((current) => current + 1);
    };
    gpu.lost?.then(onLoss, onLoss);
    return () => {
      active = false;
    };
  }, [gpu]);
  const measure = ({ nativeEvent: { layout } }) => {
    const width = PixelRatio.getPixelSizeForLayoutSize(layout.width);
    const height = PixelRatio.getPixelSizeForLayoutSize(layout.height);
    setSize(width && height ? { width, height } : null);
  };
  return (
    <View style={{ flex: 1 }} onLayout={measure}>
      {!gpu.isAvailable || gpu.backend !== 'Vulkan' ? (
        <Text>{gpu.error || 'Skia Vulkan unavailable'}</Text>
      ) : size ? (
        <CanvasRun key={generation + '-' + size.width + '-' + size.height} {...size} />
      ) : null}
    </View>
  );
}

function CanvasRun({ width, height }) {
  const canvas = useRef(null);
  const [ready, setReady] = useState(false);
  const [status, setStatus] = useState('Waiting for WebGPU canvas');
  useEffect(() => {
    if (!ready) return;
    const controller = new AbortController();
    const { signal } = controller;
    let timeout;
    const frame = requestAnimationFrame(async () => {
      if (signal.aborted) return;
      setStatus('Checking GPU pixels');
      timeout = setTimeout(() => {
        controller.abort();
        setStatus('GPU timed out. Restart the diagnostic process.');
      }, 15000);
      try {
        const result = await runNativeGpuProbe(canvas.current, signal, { width, height });
        if (!signal.aborted) {
          setStatus('Readback passed. Present requested.');
          console.log('RNQNX_GPU', JSON.stringify(result));
        }
      } catch (error) {
        if (!signal.aborted) setStatus(String(error));
      } finally {
        clearTimeout(timeout);
      }
    });
    return () => {
      controller.abort();
      clearTimeout(timeout);
      cancelAnimationFrame(frame);
    };
  }, [ready, width, height]);
  return (
    <>
      <Canvas ref={canvas} style={{ flex: 1 }} onLayout={() => setReady(true)} />
      <Text
        style={{ position: 'absolute', left: 8, top: 8, color: '#fff', backgroundColor: '#111' }}
      >
        {status}
      </Text>
    </>
  );
}
