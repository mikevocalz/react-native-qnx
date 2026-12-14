import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

// Resolve the actual parser through react-native-svg, including pnpm isolation.
const require = createRequire(import.meta.url);
const svg = createRequire(require.resolve('react-native-svg/package.json'));
const select = svg('css-select');
const fromSelect = createRequire(svg.resolve('css-select'));
const { Element } = fromSelect('domhandler');
const parser = fromSelect('css-what');
assert.equal(fromSelect('css-what/package.json').version, '8.1.0');
const path = new Element('path', { class: 'stroke accent', fill: 'red' });
const group = new Element('g', { id: 'logo' }, [path]);
path.parent = group;
const options = { xmlMode: true };
const selector = 'g#logo > path.accent[fill="red"]:not(.hidden)';
assert.deepEqual(select.selectAll(selector, [group], options), [path]);
assert.deepEqual(select.selectAll('path.hidden', [group], options), []);
assert.deepEqual(select.selectAll(parser.stringify(parser.parse(selector)), [group], options), [
  path,
]);
console.log('SVG selector dependency and XML matching passed');
