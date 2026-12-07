#!/usr/bin/env bash
# Assemble a Pages staging directory from a live site and pinned ZIP archives.
set -euo pipefail
site=$(cd "$(dirname "$0")/.." && pwd)
live=$1
archives=$2
out=$3
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
jq -r '.snapshots[] | [.tag, .archiveSha256, .receiptSha256] | @tsv' "$site/versions.json" > "$tmp/versions"
while IFS=$'\t' read -r tag digest receipt; do
  [[ $tag =~ ^candidate-[0-9a-f]{12}$ && $digest =~ ^[0-9a-f]{64}$ && $receipt =~ ^[0-9a-f]{64}$ ]]
  zip=$archives/$digest.zip
  echo "$digest  $zip" | sha256sum -c -
  unzip -q "$zip" -d "$tmp/$tag"
  [[ $(jq -er '.id' "$tmp/$tag/snapshot.json") = "$tag" ]]
  node "$site/scripts/assemble-published.mjs" "$live" "$tmp/$tag" "$receipt" "$tmp/site-$tag" "${DOCS_BASE_PATH:-/react-native-qnx}"
  live=$tmp/site-$tag
done < "$tmp/versions"
test ! -e "$out"
cp -a "$live" "$out"
