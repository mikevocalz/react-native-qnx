import { lstat, readdir, readFile, realpath } from 'node:fs/promises';
import path from 'node:path';

// Metro's default assetExts.
const ASSET_EXTENSIONS = new Set(
  (
    'bmp gif jpg jpeg png psd svg webp xml m4v mov mp4 mpeg mpg webm aac aiff caf m4a mp3 wav ' +
    'html pdf yaml yml otf ttf zip'
  )
    .split(' ')
    .map((ext) => '.' + ext)
);
const SOURCE_EXTENSIONS = new Set(['.js', '.jsx', '.mjs', '.cjs', '.ts', '.tsx']);
const SKIPPED_DIRECTORIES = new Set(['node_modules', 'build', '.git']);
const REQUIRE = /\brequire\(\s*(['"])(\.{1,2}\/[^'"]+)\1\s*\)/g;

/**
 * @param {string} directory
 * @returns {AsyncGenerator<string, void, undefined>}
 */
async function* sourceFiles(directory) {
  for (const entry of await readdir(directory, { withFileTypes: true })) {
    if (entry.isDirectory()) {
      if (!SKIPPED_DIRECTORIES.has(entry.name))
        yield* sourceFiles(path.join(directory, entry.name));
    } else if (entry.isFile() && SOURCE_EXTENSIONS.has(path.extname(entry.name))) {
      yield path.join(directory, entry.name);
    }
  }
}

/**
 * Every asset the app's sources require(), as { source, staged, referencedBy }.
 * `staged` is relative to the deploy directory. Throws on a missing asset.
 * @param {string} appRoot
 * @param {boolean} [mediaOnly]
 */
export async function referencedAssets(appRoot, mediaOnly = false) {
  const root = mediaOnly ? await realpath(appRoot) : path.resolve(appRoot);
  /** @type {Map<string, { source: string, staged: string, referencedBy: string[] }>} */
  const found = new Map();
  /** @type {string[]} */
  const missing = [];
  for await (const file of sourceFiles(root)) {
    const text = await readFile(file, 'utf8');
    for (const match of text.matchAll(REQUIRE)) {
      const specifier = match[2];
      if (!ASSET_EXTENSIONS.has(path.extname(specifier).toLowerCase())) continue;
      if (
        mediaOnly &&
        !/\.(?:bmp|gif|jpe?g|png|svg|webp|m4v|mov|mp4|mpeg|mpg|webm|aac|aiff|caf|m4a|mp3|wav)$/i.test(
          specifier
        )
      )
        continue;
      const source = path.resolve(path.dirname(file), specifier);
      const where = path.relative(root, file);
      const relative = path.relative(root, source);
      if (relative.startsWith('..') || path.isAbsolute(relative)) {
        throw new Error(`${where} requires ${specifier}, which is outside the app root ${root}`);
      }
      // Only regular media inside the app can cross the device boundary.
      // Check the whole path, including symlinked parent directories.
      if (
        mediaOnly &&
        (!relative.startsWith('assets' + path.sep) ||
          relative.split(path.sep).some((part) => part.startsWith('.')))
      ) {
        throw new Error(`Move the media file under the app assets directory: ${relative}`);
      }
      const staged = path.posix.join(
        'assets',
        ...path
          .dirname(relative)
          .split(path.sep)
          .filter((part) => part !== '.'),
        path.basename(relative)
      );
      const known = found.get(source) ?? { source, staged, referencedBy: [] };
      known.referencedBy.push(where);
      found.set(source, known);
      try {
        if (mediaOnly) {
          if ((await realpath(source)) !== source || !(await lstat(source)).isFile()) {
            missing.push(`Cannot deploy linked or non-regular media: ${relative}`);
          }
        } else await readFile(source);
      } catch {
        missing.push(`${where} requires ${specifier}, but ${relative} does not exist`);
      }
    }
  }
  if (missing.length) throw new Error([...new Set(missing)].join('\n'));
  return [...found.values()].sort((a, b) => a.staged.localeCompare(b.staged));
}
