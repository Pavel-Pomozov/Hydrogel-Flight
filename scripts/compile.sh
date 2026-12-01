#!/usr/bin/env bash

set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/common.sh"

mkdir -p "$build_dir"
echo "Compiling $(basename "$sketch_dir") for $fqbn"
"$arduino_cli" compile \
  --fqbn "$fqbn" \
  --libraries "$repo_dir/libraries" \
  --build-path "$build_dir" \
  --warnings all \
  "$sketch_dir"

