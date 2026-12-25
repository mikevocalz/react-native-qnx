# Evidence retention

`docs/evidence/` holds the receipts behind every support claim: what ran, on
which commit, host or device, with which exit status, and what was seen. On
2026-12-21 it was about 106 MB in the working tree (2,241 of about 5,000
tracked files) and about 50 MB of the 70 MB a gzip of the whole tree takes.
Most of that weight is a few kinds of file: full build logs (three are about
4 MB each), uncompressed BMP frames (eight of 3 MB each in
`pi400-v1-qualification-2026-12-08/`) and full-screen PNG captures.

This page says what belongs here, what goes elsewhere, and what guards it.

## Existing receipts are immutable

Do not recompress, convert, rename, move or delete a committed receipt file,
even a large one.

- Most receipts pin their files by hash: `SHA256SUMS`, `SHA256SUMS.txt`,
  `*.sha256`, `artifact-sha256.txt` and `receipt.json` files list SHA-256 values
  for the logs, frames and bundles beside them, including the BMPs above.
  Changing a byte breaks that receipt.
- The docs site shows, for each component and ADR, the commit that last changed
  its newest evidence file (`git log -1` in `docs-site/scripts/generate-data.mjs`).
  Touching a file moves that commit.
- `.prettierignore` keeps some receipt directories byte-identical on purpose.
- Rewriting a file does not shrink the repository. Git keeps the old blob in
  history, so a recompressed copy adds weight to every full clone. Only a
  history rewrite, which is the owner's decision (below), removes old blobs.

## What goes in the tree

Keep a receipt small enough to review in a pull request:

- The `README.md` or receipt JSON: commands, commit, host or target, exit
  status, what the result proves and what it does not.
- `SHA256SUMS` for every file the receipt relies on, including files stored
  elsewhere.
- Text logs under 1 MiB. For a longer log, commit the excerpt that proves the
  claim (with the line range it came from) and store the full log as an asset.
- Screenshots as PNG (lossless), or JPEG or WebP where exact pixels do not
  matter. If a device tool writes BMP, PPM or TIFF, convert it losslessly
  (`magick frame.bmp frame.png` with ImageMagick 7) before you commit, and record the SHA-256 of the original capture in `SHA256SUMS` next to
  the PNG's if the original bytes matter.

## What goes elsewhere

Store these as a GitHub release asset or a workflow artifact, and record the
URL and SHA-256 in the receipt:

- Full build logs, compiler output and `hermesc` logs over 1 MiB.
- Uncompressed frames, video, core dumps, bundles (`*.bundle.js`, `.hbc`),
  binaries and archives.
- Anything a reviewer does not need to read to accept the claim.

Workflow artifacts expire (GitHub's default retention is 90 days), so use a
release asset for anything a release gate or ADR cites.

## The size guard

`pnpm check:file-sizes` (`scripts/check-file-sizes.mjs`) runs in the required
`validate` job of `.github/workflows/sdk58-validation.yml` on pull requests
(not on pushes, which have no base to compare with). It compares the pull request's tree with its base commit and fails
when:

- a new file is larger than 1 MiB;
- a new file is an uncompressed raster image (`.bmp`, `.dib`, `.tif`, `.tiff`,
  `.ppm`, `.pgm`, `.pbm`, `.pnm`, `.pam`, `.tga`, `.xwd`), at any size; or
- an existing file grows from 1 MiB or less to more than 1 MiB.

Moves and renames are not new weight and pass. Files already in the base are
not re-checked. Run it locally before you push:

```sh
git fetch origin main
pnpm check:file-sizes                 # compares HEAD with merge-base(origin/main, HEAD)
pnpm check:file-sizes --base <rev>    # compares HEAD with <rev>
```

When a file must be stored as it is, add it to
`scripts/file-size-allowlist.json` with a reason a reviewer can check:

```json
{
  "entries": [
    {
      "path": "docs/evidence/example-2027-01-01/frame.bmp",
      "reason": "Byte-exact capture that SHA256SUMS in the same receipt pins; PNG copy alongside."
    }
  ]
}
```

A path ending in `/` covers a directory. Wildcards are refused, and an entry
without a reason of at least ten characters fails the check.

## Diffs and language statistics

`.gitattributes` marks the binary formats under `docs/evidence/` as `-diff`, so
`git diff` and pull request diffs show "Binary files differ" instead of
attempting a text diff, and marks evidence logs, bundles and receipt data as
`linguist-generated`, so GitHub collapses them in pull request diffs and leaves
them out of the repository's language statistics. Neither changes the stored
bytes or any checksum.

## Working with a smaller clone

Contributors who do not need the evidence can clone without its blobs. Git
fetches commits and trees, so `git log -- docs/evidence/...` still works:

```sh
git clone --filter=blob:none --sparse https://github.com/mikevocalz/react-native-qnx.git
cd react-native-qnx
git sparse-checkout set --no-cone '/*' '!/docs/evidence/'
```

Measured on a local copy on 2026-12-21: about 21 MB of `.git` and 46 MB on
disk, against about 120 MB of packed history for a full clone. `pnpm
validate:docs`, the docs site generators and some tests read files under
`docs/evidence/`; run `git sparse-checkout disable` before that work.

## Owner-only options

These change the repository for everyone and are not done by any pull request:

1. **Move old receipts to release assets and rewrite history.** For example,
   publish an `evidence-archive-2026` release holding the large logs and frames,
   update each receipt to point to the asset with its SHA-256, then remove the
   blobs from history with `git filter-repo`
   ([github.com/newren/git-filter-repo](https://github.com/newren/git-filter-repo)).
   This needs a force-push to every branch, breaks open pull requests, forks
   and existing clones, and changes every commit SHA that receipts, ADRs and
   the docs site cite. GitHub keeps old objects reachable from pull request
   refs until support removes them
   ([GitHub: removing sensitive data](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/removing-sensitive-data-from-a-repository)
   describes the same procedure).
2. **Git LFS for evidence binaries**
   ([git-lfs.com](https://git-lfs.com)). New files would be stored outside
   the Git pack, but every contributor and CI job then needs LFS installed,
   LFS storage and bandwidth count against the account's quota, and existing
   blobs stay in history unless `git lfs migrate import` rewrites it (option 1's
   cost). This repository does not enable LFS.
3. **Raise or lower the 1 MiB limit** with `--max-bytes` in the workflow step.
