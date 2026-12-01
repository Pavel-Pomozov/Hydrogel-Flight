#!/usr/bin/env bash

set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/common.sh"

port="$(find_upload_port "${1:-}")"
mkdir -p "$build_dir"

echo "Compiling and uploading $(basename "$sketch_dir")"
echo "Board: $fqbn"
echo "Port:  $port"
"$arduino_cli" compile \
  --fqbn "$fqbn" \
  --libraries "$repo_dir/libraries" \
  --build-path "$build_dir" \
  --warnings all \
  --upload \
  --port "$port" \
  "$sketch_dir"

