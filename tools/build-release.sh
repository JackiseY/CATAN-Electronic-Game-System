#!/usr/bin/env bash
# Reproduce the tested configurations without changing a connected device.
set -euo pipefail
repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
command -v idf.py >/dev/null || { echo "Activate ESP-IDF v6.1 export.sh first." >&2; exit 1; }
if [[ "$(idf.py --version)" != "ESP-IDF v6.1" ]]; then
  echo "This release was tested with ESP-IDF v6.1; activate that toolchain." >&2
  exit 1
fi
for target in s3 wroom; do
  project="$repo_dir"; chip=esp32s3
  if [[ "$target" == wroom ]]; then project="$repo_dir/wroom_firmware"; chip=esp32; fi
  build_dir="$project/build/release-$target"
  mkdir -p "$build_dir"
  if [[ -f "$build_dir/sdkconfig" ]] && ! cmp -s "$repo_dir/configs/sdkconfig.$target" "$build_dir/sdkconfig"; then
    echo "Existing $build_dir/sdkconfig differs. Use a fresh release build directory." >&2
    exit 1
  fi
  cp "$repo_dir/configs/sdkconfig.$target" "$build_dir/sdkconfig"
  (cd "$project" && idf.py -B "$build_dir" -D SDKCONFIG="$build_dir/sdkconfig" -D IDF_TARGET="$chip" build)
done
