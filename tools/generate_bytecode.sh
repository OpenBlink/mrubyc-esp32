#!/usr/bin/env bash
set -euo pipefail

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
check=false
if [[ ${1:-} == --check ]]; then
  check=true
  shift
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mrbc=$(realpath -- "${1:?Usage: generate_bytecode.sh [--check] MRBC}")
rite_version=$(sed -n 's/^static const char RITE_VERSION\[4\] = "\([^"]*\)";$/\1/p' "$root/vendor/mrubyc/src/load.c")
if [[ ! $rite_version =~ ^[0-9A-Za-z]{4}$ ]]; then
  printf 'Cannot determine the vendored RITE version\n' >&2
  exit 1
fi

probe_rb="$work/probe.rb"
probe_mrb="$work/probe.mrb"
expected_rite="$work/expected-rite"
printf 'nil\n' >"$probe_rb"
printf 'RITE%s' "$rite_version" >"$expected_rite"
"$mrbc" --remove-lv -o "$probe_mrb" "$probe_rb"
if ! cmp -s -n 8 "$expected_rite" "$probe_mrb"; then
  printf 'Expected mrbc emitting RITE%s bytecode\n' "$rite_version" >&2
  exit 1
fi

if "$check"; then
  shopt -s nullglob
  for header in "$root"/examples/*/main/*_bytecode.h "$root"/test_app/main/*_bytecode.h; do
    script="${header%/main/*}/$(basename -- "$header" _bytecode.h).rb"
    if [[ ! -f "$script" ]]; then
      printf 'Orphaned bytecode header: %s (missing %s)\n' "${header#"$root"/}" "${script#"$root"/}" >&2
      exit 1
    fi
  done
fi

for script in "$root"/examples/*/*.rb "$root"/test_app/*.rb; do
  symbol=$(basename -- "$script" .rb)_bytecode
  header="$(dirname -- "$script")/main/$symbol.h"
  if "$check"; then
    "$mrbc" --remove-lv "-B$symbol" -o "$work/$symbol.h" "$script"
    diff -u "$header" "$work/$symbol.h"
  else
    "$mrbc" --remove-lv "-B$symbol" -o "$header" "$script"
  fi
done
