#!/usr/bin/env node

import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import path from 'node:path';

// This lane must fail closed: CTest success with only the two smoke tests is
// not evidence that Qt, Fabric, the current Hermes source or Metro ran.
const preset = 'linux-host-renderer';
const build = path.resolve('build', preset);
const expectedTests = [
  'rnqnx_g0_cxx20_probe',
  'rnqnx_gesture_core_test',
  'qnx_screen_surface_host_test',
  'rnqnx_hermes_probe',
  'rnqnx_hermes_build_mode',
  'qt_react_host_host_test',
  'rnqnx_linking_runtime_test',
  'qt_react_host_js_thread_host_test',
  'rnqnx_runtime_robustness_host_test',
  'rnqnx_rn_headers_probe',
  'shadow_view_mutation_adapter_host_test',
  'shadow_tree_mounting_host_test',
  'rnqnx_legend_grid_host_test',
  'qtquick_mounting_layer_host_test',
  'rnqnx_qtquick_host_probe',
  'rnqnx_playground_rejects_reported_fatal',
  'rnqnx_playground_allows_reported_soft',
  'rnqnx_marathon_rejects_cute_keyboard',
  'rnqnx_marathon_rejects_qt_documents',
];

/** @param {string} command @param {string[]} args @param {boolean} capture */
function run(command, args, capture = false) {
  const result = spawnSync(command, args, {
    encoding: 'utf8',
    stdio: capture ? 'pipe' : 'inherit',
    env: {
      ...process.env,
      QT_QPA_PLATFORM: 'offscreen',
      QSG_RHI_BACKEND: 'software',
      QT_QUICK_BACKEND: 'software',
    },
  });
  if (result.error) throw result.error;
  if (result.status !== 0) {
    if (capture) process.stderr.write(result.stderr ?? '');
    throw new Error(`${command} failed (${result.signal ?? result.status})`);
  }
  return result.stdout;
}

if (process.platform !== 'linux') {
  throw new Error('The reproducible full-renderer lane currently targets Linux.');
}
run('cmake', ['--preset', preset]);
const cache = readFileSync(path.join(build, 'CMakeCache.txt'), 'utf8');
if (/^RNQNX_ENABLE_TEXT_INPUT_CONTRACT:BOOL=ON$/m.test(cache)) {
  expectedTests.push(
    'rnqnx_text_input_probe',
    'rnqnx_text_input_bridge_test',
    'rnqnx_text_input_rejects_interception'
  );
}
if (/^RNQNX_ENABLE_ACCESSIBILITY_BRIDGE:BOOL=ON$/m.test(cache)) {
  expectedTests.push(
    'rnqnx_accessibility_view_test',
    'rnqnx_accessibility_semantics_test',
    'rnqnx_accessibility_action_probe',
    'rnqnx_accessibility_action_native_test',
    'rnqnx_accessibility_action_rejects_interception',
    'rnqnx_accessibility_action_rejects_registration'
  );
}
const disabledQtTests = [];
for (const [feature, name] of [
  ['TABLET_INPUT', 'qt_tablet_input'],
  ['QT_DOCUMENTS', 'qt_documents'],
  ['QT_DOCUMENTS', 'qt_documents_hit'],
  ['QT_DOCUMENTS', 'qt_documents_nitro'],
  ['NITRO_VISION_CAMERA', 'nitro_vision_camera'],
  ['CUTE_KEYBOARD', 'rnqnx_cute_keyboard_smoke'],
]) {
  const enabled = new RegExp(`^RNQNX_ENABLE_${feature}:BOOL=ON$`, 'm').test(cache);
  if (enabled) expectedTests.push(name);
  else disabledQtTests.push(name);
}
// A Nitro HybridView (camera.PreviewView-shaped) mounted through Fabric.
if (/^RNQNX_ENABLE_NITRO_HYBRID_VIEWS:BOOL=ON$/m.test(cache)) {
  expectedTests.push('rnqnx_nitro_hybrid_view_host_test');
} else {
  disabledQtTests.push('rnqnx_nitro_hybrid_view_host_test');
}
if (/^RNQNX_ENABLE_WINDOW_API:BOOL=ON$/m.test(cache)) {
  expectedTests.push(
    'rnqnx_window_api',
    'rnqnx_nitro_qt_test',
    'rnqnx_nitro_release_receivers',
    'rnqnx_nitro_dispatcher_patch_contract'
  );
} else {
  disabledQtTests.push('rnqnx_window_api');
}
const workletsTests = [
  'rnqnx_worklets_integration_host_test',
  'rnqnx_worklets_rejects_missing_bootstrap',
];
const workletsEnabled = ['WORKLETS', 'REANIMATED', 'GESTURE_HANDLER'].every((feature) =>
  new RegExp(`^RNQNX_ENABLE_${feature}:BOOL=ON$`, 'm').test(cache)
);
if (workletsEnabled) expectedTests.push(...workletsTests);
// Two touch points through Qt's input path to the Gesture Handler registry.
const gestureQtInputTest = 'rnqnx_gesture_qt_input_test';
const gestureHandlerEnabled = /^RNQNX_ENABLE_GESTURE_HANDLER:BOOL=ON$/m.test(cache);
if (gestureHandlerEnabled) expectedTests.push(gestureQtInputTest);
for (const [feature, tests] of [
  ['SVG', ['rnqnx_qt_svg_test', 'rnqnx_qt_svg_fabric_test']],
  [
    'RNSVG',
    [
      'rnqnx_qt_rnsvg_test',
      'rnqnx_qt_rnsvg_scene_test',
      'rnqnx_qt_rnsvg_filter_test',
      'rnqnx_qt_rnsvg_text_test',
      'rnqnx_qt_rnsvg_image_test',
      'rnqnx_qt_rnsvg_foreignobject_test',
      'rnqnx_qt_rnsvg_loader_test',
      'rnqnx_qt_rnsvg_fixtures_test',
      'rnqnx_qt_rnsvg_fabric_test',
      'rnqnx_qt_rnsvg_image_fabric_test',
      'rnqnx_qt_rnsvg_corpus_test',
      'rnqnx_qt_rnsvg_corpus_test_1',
      'rnqnx_qt_rnsvg_corpus_test_2',
      'rnqnx_qt_rnsvg_corpus_test_3',
      'rnqnx_qt_rnsvg_values_test',
    ],
  ],
  [
    'NATIVE_UI',
    [
      'rnqnx_qt_native_ui_test',
      'rnqnx_image_units_test',
      'rnqnx_expo_image_item_test',
      'rnqnx_image_fetch_queue_test',
      'rnqnx_image_hash_vectors_test',
    ],
  ],
  ['EXPO_IMAGE', ['rnqnx_expo_image_module_host_test', 'rnqnx_expo_image_fabric_host_test']],
  ['MOTION', ['rnqnx_qt_motion_test']],
  ['GRAPHICS', ['rnqnx_qt_graphics', 'rnqnx_qt_graphics_null']],
]) {
  if (new RegExp(`^RNQNX_ENABLE_QT_${feature}:BOOL=ON$`, 'm').test(cache)) {
    expectedTests.push(...tests);
  } else {
    disabledQtTests.push(...tests);
  }
}
run('cmake', ['--build', '--preset', preset]);
const inventory = run('ctest', ['--test-dir', build, '--show-only=json-v1'], true);
const registered = new Set(
  JSON.parse(inventory).tests.map(/** @param {{name: string}} test */ (test) => test.name)
);
for (const name of expectedTests) {
  if (!registered.has(name)) throw new Error(`Required host-renderer test missing: ${name}`);
}
for (const name of disabledQtTests) {
  if (registered.has(name)) throw new Error(`Disabled Qt feature registered a test: ${name}`);
}
if (!gestureHandlerEnabled && registered.has(gestureQtInputTest)) {
  throw new Error(`Disabled runtime feature registered a test: ${gestureQtInputTest}`);
}
if (!workletsEnabled) {
  for (const name of workletsTests) {
    if (registered.has(name))
      throw new Error(`Disabled runtime feature registered a test: ${name}`);
  }
}
mkdirSync(path.join(build, 'evidence'), { recursive: true });
writeFileSync(path.join(build, 'evidence', 'ctest-inventory.json'), inventory);
run('ctest', ['--preset', preset, '--output-junit', path.join(build, 'evidence', 'ctest.xml')]);
console.log(
  'RNQNX_FULL_HOST_RENDERER_OK Qt Hermes Fabric Metro host tests passed (not QNX target proof)'
);
