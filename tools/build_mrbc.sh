#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-3-Clause
set -euo pipefail

install_dir=$(realpath -m "${1:?Usage: build_mrbc.sh INSTALL_DIR}")
release=4.1.1
source_sha=6cda5e4653568443f92006a0e46febd746098bd789ebac1feafa2498b953f299
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

archive="mruby-$release.tar.gz"
curl --fail --silent --show-error --location --retry 3 \
  "https://github.com/mruby/mruby/releases/download/$release/$archive" -o "$work/mruby.tar.gz"
printf '%s  %s\n' "$source_sha" "$work/mruby.tar.gz" | sha256sum --check
tar -xzf "$work/mruby.tar.gz" -C "$work"
source_dir="$work/mruby-$release"
compiler="$source_dir/build/host/mrbc/bin/mrbc"
(
  cd "$source_dir"
  MRUBY_CONFIG=default rake -j 2 "$compiler"
)
install -D -m 0755 "$compiler" "$install_dir/bin/mrbc"
