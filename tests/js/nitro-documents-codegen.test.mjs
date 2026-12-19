// The QnxDocuments spec on the general path of the Nitro platform adapter:
// an array of a named struct as a Promise value, string[] callback arguments,
// and the shapes that path still rejects.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { parseHybridSpec, renderGeneralBinding } from '../../scripts/nitro-platform-codegen.mjs';

const source = await readFile('packages/qnx-nitro-runtime/specs/QnxDocuments.nitro.ts', 'utf8');
const spec = parseHybridSpec(source, 'QnxDocuments');
assert.deepEqual(
  spec.structs.map((s) => s.name),
  ['QnxDocumentFile']
);
assert.deepEqual(
  spec.methods.map((m) => m.name),
  ['pick', 'cancelPicks', 'addDropTarget', 'removeDropTarget']
);
const output = renderGeneralBinding(spec);
assert.match(output, /struct JSIConverter<rnqnx::nitro::QnxDocumentFile> final/);
assert.match(
  output,
  /MemberSignature<decltype\(&QnxDocuments::pick\)>::Return, margelo::nitro::Promise<std::vector<QnxDocumentFile>>>/
);
assert.match(
  output,
  /margelo::nitro::Callback<void\(std::string, std::string, std::vector<std::string>, std::vector<std::string>, std::vector<std::string>\)>/
);
assert.match(output, /registerHybridConstructor\(&QnxDocuments::create\)/);

// The struct converter exists only in the generated binding, so a struct
// array may not cross a callback, a property or a struct field.
/** @type {Array<[string, string]>} */
const invalid = [
  ['struct array in a callback', source.replace('names: string[],', 'names: QnxDocumentFile[],')],
  [
    'struct array property',
    source.replace(
      'cancelPicks(): void;',
      'cancelPicks(): void;\n  readonly recent: QnxDocumentFile[];'
    ),
  ],
  [
    'struct array parameter',
    source.replace('pick(multiple: boolean)', 'pick(multiple: QnxDocumentFile[])'),
  ],
  ['struct array field', source.replace('mimeType: string;', 'mimeType: QnxDocumentFile[];')],
  ['number array value', source.replace('Promise<QnxDocumentFile[]>', 'Promise<number[]>')],
  ['unknown struct array', source.replace('Promise<QnxDocumentFile[]>', 'Promise<Missing[]>')],
];
for (const [name, changed] of invalid) {
  assert.notEqual(changed, source, `${name} fixture must change the spec`);
  assert.throws(() => parseHybridSpec(changed, 'QnxDocuments'), `${name} must be rejected`);
}
console.log('nitro-documents-codegen.test.mjs passed');
