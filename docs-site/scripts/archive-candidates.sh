#!/usr/bin/env bash
# Run from the repository root on trusted main. Archive approved CI exports
# separately from the source tree so they survive Actions artifact expiry.
set -euo pipefail
archive=$1
# An empty registry is a valid live-only deployment.
count=$(jq -er '.snapshots | arrays | length' docs-site/versions.json)
if [[ $count = 0 ]]; then exit 0; fi
ref=refs/heads/docs-snapshots
if git ls-remote --exit-code origin "$ref" >/dev/null; then
  git fetch --no-tags --depth=1 origin "$ref"
  git worktree add --detach "$archive" FETCH_HEAD
else
  status=$?
  [ "$status" = 2 ] || exit "$status"
  git worktree add --orphan -b docs-snapshots "$archive"
fi
mkdir -p "$archive/archives"
jq -er '.snapshots[] | [.archiveSha256, (.artifactId | tostring)] | @tsv' docs-site/versions.json > "$archive/../snapshots.tsv"
while IFS=$'\t' read -r digest artifact; do
  [[ $digest =~ ^[a-f0-9]{64}$ && $artifact =~ ^[1-9][0-9]*$ ]]
  file=$archive/archives/$digest.zip
  if [[ ! -f $file ]]; then
    gh api "repos/$GITHUB_REPOSITORY/actions/artifacts/$artifact/zip" > "$file"
  fi
  echo "$digest  $file" | sha256sum -c -
done < "$archive/../snapshots.tsv"
git -C "$archive" add -- archives
if ! git -C "$archive" diff --cached --quiet; then
  git -C "$archive" -c user.name='github-actions[bot]' -c user.email='41898282+github-actions[bot]@users.noreply.github.com' commit -m "Archive reviewed documentation exports"
  git -C "$archive" push origin HEAD:"$ref"
fi
