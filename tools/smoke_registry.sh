#!/usr/bin/env bash
set -euo pipefail

namespace=${1:-}
version=${2:-}
if [[ $# != 2 || ! $namespace =~ ^[a-z0-9][a-z0-9_-]*$ || ! $version =~ ^[0-9][0-9A-Za-z.+~-]*$ ]]; then
  printf 'Usage: %s <staging-namespace> <registry-version>\n' "$0" >&2
  exit 2
fi

component="$namespace/mrubyc-esp32"
registry=https://components-staging.espressif.com
project=$(mktemp -d)
trap 'rm -rf -- "$project"' EXIT
cp -R examples/hello/. "$project"
printf 'dependencies:\n  %s:\n    version: "==%s"\n    registry_url: "%s"\n' \
  "$component" "$version" "$registry" > "$project/main/idf_component.yml"
idf.py -C "$project" -D IDF_TARGET=esp32 build

python - "$project/dependencies.lock" "$component" "$version" "$registry" <<'PY'
import sys
from pathlib import Path

from ruamel.yaml import YAML

lock_path, component, version, registry = sys.argv[1:]
with Path(lock_path).open(encoding="utf-8") as lock_file:
    lock = YAML(typ="safe").load(lock_file)
dependency = lock.get("dependencies", {}).get(component, {})
source = dependency.get("source", {})
if (
    dependency.get("version") != version
    or source.get("type") != "service"
    or source.get("registry_url", source.get("service_url", "")).rstrip("/") != registry
):
    raise SystemExit(f"Expected {component} =={version} from {registry} in dependencies.lock")
print(f"Verified {component} =={version} from {registry}")
PY
