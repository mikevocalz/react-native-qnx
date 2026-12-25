import assert from 'node:assert/strict';
import { test } from 'node:test';
import {
  VariantError,
  registrations,
  renderRegister,
  rewriteDecorators,
  viewStub,
} from '../../scripts/nitro-qnx-variant.mjs';

const root = `import { Android, Apple, type HybridObject } from 'react-native-nitro-modules'
@Apple({ language: 'swift', implementation: { className: 'VisionCamera' } })
@Android({ language: 'kotlin', implementation: { className: 'VisionCamera' } })
export declare class CameraFactory extends HybridObject {
  constructor()
}
`;

test('a constructible root becomes C++ with the configured implementation', () => {
  const { source, classes } = rewriteDecorators(root, {
    CameraFactory: { className: 'VisionCamera', include: 'VisionCamera.hpp' },
  });
  assert.deepEqual(classes, [{ name: 'CameraFactory', constructible: true }]);
  const options =
    "language: 'c++', implementation: { className: 'VisionCamera', include: '\"VisionCamera.hpp\"' }";
  assert.ok(source.includes(`@Apple({ ${options} })\n@Android({ ${options} })`));
  assert.ok(!source.includes("'swift'") && !source.includes("'kotlin'"));
});

test('a root without a configured implementation fails', () => {
  assert.throws(() => rewriteDecorators(root, {}), VariantError);
});

test('inheritance flags survive and multi-line decorators are matched', () => {
  const base = `@Apple({
  language: 'swift',
  allowMultipleImplementations: true,
  allowInheritance: true,
})
@Android({ language: 'kotlin', allowMultipleImplementations: true, allowInheritance: true })
export declare class CameraOutput extends HybridObject {}
`;
  const { source, classes } = rewriteDecorators(base, {});
  assert.deepEqual(classes, [{ name: 'CameraOutput', constructible: false }]);
  assert.ok(
    source.startsWith(
      "@Apple({ language: 'c++', allowInheritance: true, allowMultipleImplementations: true })"
    )
  );
});

test('a decorator string containing a parenthesis does not end the match', () => {
  const tricky = `@Apple({ language: 'swift', implementation: { className: 'A(b)' } })
@Android({ language: 'kotlin', implementation: { className: 'A' } })
export declare class Weird extends HybridObject { constructor() }
`;
  const { classes } = rewriteDecorators(tricky, {
    Weird: { className: 'Weird', include: 'Weird.hpp' },
  });
  assert.deepEqual(classes, [{ name: 'Weird', constructible: true }]);
});

test('implementation names and include paths are validated', () => {
  assert.throws(
    () => rewriteDecorators(root, { CameraFactory: { className: 'X; evil', include: 'X.hpp' } }),
    VariantError
  );
  assert.throws(
    () => rewriteDecorators(root, { CameraFactory: { className: 'X', include: '"x.h' } }),
    VariantError
  );
});

test('a view keeps its other exports and loses its decorators and HybridView base', () => {
  const view = `import { Android, Apple, type HybridView } from 'react-native-nitro-modules'
export type PreviewResizeMode = 'cover' | 'contain'
@Apple({ language: 'swift', implementation: { className: 'HybridPreviewView' } })
@Android({ language: 'kotlin', implementation: { className: 'HybridPreviewView', package: ['views'] } })
export declare class PreviewView extends HybridView {
  resizeMode?: PreviewResizeMode
}

export * from '#nitro/PreviewView'

export type PreviewViewMethods = Pick<PreviewView, 'resizeMode'>
`;
  const stub = viewStub(view, 'PreviewView');
  assert.ok(!/@(Apple|Android)\(/.test(stub));
  assert.ok(stub.includes('export declare class PreviewView {'));
  assert.ok(stub.includes('export type PreviewResizeMode'));
  assert.ok(stub.includes('export type PreviewViewMethods'));
  assert.ok(!stub.includes("from '#nitro/PreviewView'"));
  assert.throws(() => viewStub(view, 'OtherView'), VariantError);
});

test('registrations come from the generated OnLoad and render with qualified names', () => {
  const onLoad = `
    HybridClassRegistry::registerHybridClass("camera.CameraFactory", HybridCameraFactorySpec::Class::get());
    HybridClassRegistry::registerHybridClass("camera.Photo", margelo::nitro::camera::HybridPhotoSpec::Class::get());`;
  const entries = registrations(onLoad);
  assert.deepEqual(entries, [
    { key: 'camera.CameraFactory', className: 'HybridCameraFactorySpec' },
    { key: 'camera.Photo', className: 'margelo::nitro::camera::HybridPhotoSpec' },
  ]);
  const source = renderRegister('VisionCamera', ['camera'], entries);
  assert.ok(source.includes('void registerVisionCamera() {'));
  assert.ok(source.includes('#include <VisionCamera/HybridCameraFactorySpec.hpp>'));
  assert.ok(
    source.includes(
      'registerHybridClass("camera.CameraFactory", ::margelo::nitro::camera::HybridCameraFactorySpec::Class::get());'
    )
  );
  assert.ok(source.includes('margelo::nitro::camera::HybridPhotoSpec::Class::get()'));
  assert.ok(source.includes('if (!HybridClassRegistry::hasHybridClass("camera.Photo"))'));
});
