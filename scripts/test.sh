#!/usr/bin/env bash

set -euo pipefail
repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
"$repo_dir/tests/run_tests.sh"

