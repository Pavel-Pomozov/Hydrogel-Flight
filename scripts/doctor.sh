#!/usr/bin/env bash

set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/common.sh"

echo "Arduino CLI: $arduino_cli"
"$arduino_cli" version
echo
echo "Required core: $fqbn"
if ! "$arduino_cli" board listall | awk -v board="$fqbn" '$0 ~ board { found=1 } END { exit !found }'; then
  echo "ERROR: The MicroLab board core is not installed." >&2
  echo "Open Arduino IDE Boards Manager and install the ISS300 core." >&2
  exit 1
fi
echo "MicroLab board definition found."
echo
echo "Detected ports:"
"$arduino_cli" board list
echo
echo "Sketch: $sketch_dir"
echo "Local libraries: $repo_dir/libraries"
echo "Environment check passed."

