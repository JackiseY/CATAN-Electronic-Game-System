#!/usr/bin/env bash
# Real headless LVGL, mocked UART/NVS. No hardware is opened or flashed.
set -euo pipefail
repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/catan-ui-tests.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
cmake -S "$repo_dir/tests/ui" -B "$test_dir" -G Ninja
cmake --build "$test_dir" --target game-ui -j 4
"$test_dir/game-ui"
