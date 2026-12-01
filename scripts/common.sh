#!/usr/bin/env bash

set -euo pipefail

repo_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
sketch_dir="${SKETCH_DIR:-$repo_dir/Hydrogel_Flight}"
if [[ "$sketch_dir" != /* ]]; then
  sketch_dir="$repo_dir/$sketch_dir"
fi
if [[ ! -d "$sketch_dir" ]]; then
  echo "Sketch directory does not exist: $sketch_dir" >&2
  exit 1
fi
build_dir="$repo_dir/build"
fqbn="${FQBN:-ISS300:rp2040:microlab_rp2350}"

find_arduino_cli() {
  if [[ -n "${ARDUINO_CLI:-}" && -x "$ARDUINO_CLI" ]]; then
    printf '%s\n' "$ARDUINO_CLI"
    return
  fi

  if command -v arduino-cli >/dev/null 2>&1; then
    command -v arduino-cli
    return
  fi

  local bundled_cli="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
  if [[ -x "$bundled_cli" ]]; then
    printf '%s\n' "$bundled_cli"
    return
  fi

  echo "Arduino CLI was not found." >&2
  echo "Install Arduino IDE or set ARDUINO_CLI=/absolute/path/to/arduino-cli." >&2
  return 1
}

arduino_cli="$(find_arduino_cli)"

find_upload_port() {
  local requested_port="${1:-}"
  if [[ -n "$requested_port" ]]; then
    if [[ ! -e "$requested_port" ]]; then
      echo "Port does not exist: $requested_port" >&2
      return 1
    fi
    printf '%s\n' "$requested_port"
    return
  fi

  local detected_port
  detected_port="$("$arduino_cli" board list | awk -v board="$fqbn" '$0 ~ board { print $1; exit }')"
  if [[ -n "$detected_port" ]]; then
    printf '%s\n' "$detected_port"
    return
  fi

  local candidates=()
  local candidate
  for candidate in /dev/cu.usbmodem* /dev/cu.usbserial*; do
    [[ -e "$candidate" ]] && candidates+=("$candidate")
  done

  if [[ ${#candidates[@]} -eq 1 ]]; then
    printf '%s\n' "${candidates[0]}"
    return
  fi

  echo "Could not identify exactly one MicroLab upload port." >&2
  echo "Connect the board and run: ./scripts/list-ports.sh" >&2
  echo "Then upload with: ./scripts/upload.sh /dev/cu.YOUR_PORT" >&2
  return 1
}
