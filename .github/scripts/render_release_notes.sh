#!/usr/bin/env bash
set -euo pipefail

version=$1
tag=$2
archive=$3
sha256=$4
repo_url="https://github.com/$GH_REPO"
source="$repo_url/blob/$tag"

changelog=$(gh api --method POST "repos/$GH_REPO/releases/generate-notes" \
  -f "tag_name=$tag" -f configuration_file_path=.github/release.yml --jq '.body')

cat <<EOF
This release packages the compact mruby/c Ruby VM for ESP-IDF as a managed component.

## Install

From your ESP-IDF project directory:

\`\`\`sh
idf.py add-dependency "openblink/mrubyc-esp32==$version"
\`\`\`

[ESP Component Registry](https://components.espressif.com/components/openblink/mrubyc-esp32/versions/$version) · [README]($source/README.md) · [DeepWiki](https://deepwiki.com/OpenBlink/mrubyc-esp32)

## Compatibility and upgrade notes

See the tagged README for [ESP-IDF requirements]($source/README.md#requirements), [compiler and bytecode instructions]($source/README.md#run-a-script), and [configuration and known limitations]($source/README.md#configuration). When upgrading, check the required mruby compiler and bytecode format before reusing existing bytecode.

## Verify the release archive

Download [\`$archive\`]($repo_url/releases/download/$tag/$archive), then check its SHA-256 and signed build provenance:

\`\`\`sh
printf '%s  %s\n' '$sha256' '$archive' | sha256sum --check
gh attestation verify '$archive' --repo '$GH_REPO' \\
  --signer-workflow '$GH_REPO/.github/workflows/upload.yml' \\
  --source-ref 'refs/tags/$tag'
\`\`\`

## License

[BSD 3-Clause]($source/LICENSE), with [upstream mruby/c notices]($source/vendor/mrubyc/LICENSE) and the [Unicode license]($source/vendor/mrubyc/LICENSE.unicode).
EOF

if [[ -n "$changelog" ]]; then
  printf '\n<details>\n<summary>Full changelog</summary>\n\n%s\n\n</details>\n' "$changelog"
fi
