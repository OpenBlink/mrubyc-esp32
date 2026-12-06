#!/usr/bin/env bash
set -euo pipefail

version=$1
tag=$2
sha256=$3
archive=(dist/*.tgz)
printf '%s  %s\n' "$sha256" "${archive[0]}" | sha256sum --check

asset=${archive[0]//\~/.}
notes="$RUNNER_TEMP/release-notes.md"
bash "$(dirname "$0")/render_release_notes.sh" "$version" "$tag" "${asset##*/}" "$sha256" > "$notes"

if [[ $asset != "${archive[0]}" ]]; then
  mv -- "${archive[0]}" "$asset"
fi
gh release create "$tag" "$asset" --verify-tag --notes-file "$notes"
