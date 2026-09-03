#!/usr/bin/env bash

set -euo pipefail
source "$(cd "$(dirname "$0")" && pwd)/common.sh"

port="$(find_upload_port "${1:-}")"
echo "Opening serial monitor on $port. Press Ctrl-C to exit."
"$arduino_cli" monitor --port "$port" --fqbn "$fqbn" --timestamp

