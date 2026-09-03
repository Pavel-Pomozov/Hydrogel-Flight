#!/usr/bin/env bash
set -euo pipefail

project_dir="$(cd "$(dirname "$0")/.." && pwd)"
test_dir="$project_dir/tests"
build_dir="$test_dir/build"
mkdir -p "$build_dir"

c++ -std=c++17 -Wall -Wextra -Werror -pedantic \
  -I"$test_dir/mocks" \
  -I"$project_dir/Hydrogel_Flight" \
  "$test_dir/test_firmware.cpp" \
  "$test_dir/mock_runtime.cpp" \
  -o "$build_dir/test_firmware"

scenarios=(
  happy
  blockage_recovery
  gel_timeout
  mix_timeout
  blockage_failure
  over_temperature
  temperature_sensor_failure
  optical_reference_failure
  camera_initialization_failure
  camera_capture_failure
  abort_reset
  millis_rollover
)

for scenario in "${scenarios[@]}"; do
  "$build_dir/test_firmware" "$scenario"
done
