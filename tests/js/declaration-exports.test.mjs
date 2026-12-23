// Each hand-written .d.ts in packages/ shadows its .js twin, so `tsc` never
// compares the two. This test does: the value names a declaration file exports
// must be the names its CommonJS module puts on `module.exports`.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';

const require = createRequire(import.meta.url);
/** @type {typeof import('@typescript/typescript6')} */
const ts = require('@typescript/typescript6');
const root = path.resolve(import.meta.dirname, '..', '..');

/** Declaration file → its runtime module, relative to the repository root. */
const PAIRS = [
  ['packages/metro-config-qnx/src/index.d.ts', 'packages/metro-config-qnx/src/index.js'],
  ['packages/metro-config-qnx/public-entry.d.ts', 'packages/metro-config-qnx/public-entry.js'],
  ['packages/metro-config-marathon/src/index.d.ts', 'packages/metro-config-marathon/src/index.js'],
  ['packages/react-native-marathon/index.d.ts', 'packages/react-native-marathon/index.js'],
  ['packages/qnx-nitro-runtime/index.d.ts', 'packages/qnx-nitro-runtime/index.js'],
  ['packages/qnx-nitro-runtime/window.d.ts', 'packages/qnx-nitro-runtime/window.js'],
  ['packages/react-native-qnx/adaptive/index.d.ts', 'packages/react-native-qnx/adaptive/index.js'],
  [
    'packages/react-native-qnx/adaptive/AdaptiveGrid.d.ts',
    'packages/react-native-qnx/adaptive/AdaptiveGrid.js',
  ],
  [
    'packages/react-native-qnx/adaptive/AdaptiveShell.d.ts',
    'packages/react-native-qnx/adaptive/AdaptiveShell.js',
  ],
  [
    'packages/react-native-qnx/adaptive/GridLayout.d.ts',
    'packages/react-native-qnx/adaptive/GridLayout.js',
  ],
  [
    'packages/react-native-qnx/adaptive/WindowSizeClass.d.ts',
    'packages/react-native-qnx/adaptive/WindowSizeClass.js',
  ],
  ['packages/react-native-qnx/qt/index.d.ts', 'packages/react-native-qnx/qt/index.js'],
  ['packages/react-native-qnx/qt/documents.d.ts', 'packages/react-native-qnx/qt/documents.js'],
];

/** @param {string} file */
function parse(file) {
  const text = readFileSync(path.join(root, file), 'utf8');
  return ts.createSourceFile(file, text, ts.ScriptTarget.Latest, true);
}

/** @param {import('@typescript/typescript6').Node} node */
const isExported = (node) =>
  ts.canHaveModifiers(node) &&
  (ts.getModifiers(node) ?? []).some((m) => m.kind === ts.SyntaxKind.ExportKeyword);

/**
 * Value names a declaration file exports; `export =` counts as `export=`.
 * @param {string} file
 */
export function declaredValues(file) {
  const names = new Set();
  for (const statement of parse(file).statements) {
    if (ts.isExportAssignment(statement)) {
      names.add(statement.isExportEquals ? 'export=' : 'default');
    } else if (ts.isExportDeclaration(statement)) {
      if (statement.isTypeOnly || !statement.exportClause) continue;
      if (!ts.isNamedExports(statement.exportClause)) continue;
      for (const element of statement.exportClause.elements) {
        if (!element.isTypeOnly) names.add(element.name.text);
      }
    } else if (
      isExported(statement) &&
      (ts.isFunctionDeclaration(statement) || ts.isClassDeclaration(statement)) &&
      statement.name
    ) {
      names.add(statement.name.text);
    } else if (isExported(statement) && ts.isVariableStatement(statement)) {
      for (const declaration of statement.declarationList.declarations) {
        if (ts.isIdentifier(declaration.name)) names.add(declaration.name.text);
      }
    }
  }
  return names;
}

/**
 * Names a CommonJS module assigns to `module.exports`; a non-object export is `export=`.
 * @param {string} file
 */
export function moduleExports(file) {
  const names = new Set();
  let assignments = 0;
  /** @param {import('@typescript/typescript6').Node} node */
  const visit = (node) => {
    if (
      ts.isBinaryExpression(node) &&
      node.operatorToken.kind === ts.SyntaxKind.EqualsToken &&
      node.left.getText() === 'module.exports'
    ) {
      assignments += 1;
      if (!ts.isObjectLiteralExpression(node.right)) {
        names.add('export=');
        return;
      }
      for (const property of node.right.properties) {
        assert.ok(
          property.name && (ts.isIdentifier(property.name) || ts.isStringLiteral(property.name)),
          `${file}: module.exports needs plainly named properties`
        );
        names.add(property.name.text);
      }
    }
    ts.forEachChild(node, visit);
  };
  visit(parse(file));
  assert.equal(assignments, 1, `${file}: expected exactly one module.exports assignment`);
  return names;
}

for (const [declaration, implementation] of PAIRS) {
  assert.ok(existsSync(path.join(root, implementation)), `${implementation} is missing`);
  assert.deepEqual(
    [...declaredValues(declaration)].sort(),
    [...moduleExports(implementation)].sort(),
    `${declaration} and ${implementation} export different values`
  );
}

console.log(`declaration-exports: ${PAIRS.length} declaration files match their modules`);
