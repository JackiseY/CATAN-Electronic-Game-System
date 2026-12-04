#!/usr/bin/env bash
# Host-only regression checks; no BLE device, SD card, or serial port is touched.
set -euo pipefail
repo_dir="$(cd "$(dirname "$0")/.." && pwd)"
cd "$repo_dir"
cjson_dir="wroom_firmware/managed_components/espressif__cjson/cJSON"
if [[ ! -f "$cjson_dir/cJSON.c" ]]; then
  echo "Build wroom_firmware once with ESP-IDF to resolve pinned cJSON 1.7.19." >&2
  exit 1
fi
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/catan-board-tests.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
# Linux requires explicit libm for the production JSON parser's floor() calls.
cc -std=c11 -fsanitize=address,undefined -I tests/stubs -I wroom_firmware/main   -I "$cjson_dir" tests/board_json.c wroom_firmware/main/board_config.c   wroom_firmware/main/board_storage.c "$cjson_dir/cJSON.c" -o "$test_dir/board-json" -lm
"$test_dir/board-json" "$test_dir/board.json"
cc -std=c11 -fsanitize=address,undefined -I "$cjson_dir" -c wroom_firmware/main/board_config.c -o "$test_dir/board-config.o"
cc -std=c11 -fsanitize=address,undefined -I "$cjson_dir" -c "$cjson_dir/cJSON.c" -o "$test_dir/cjson.o"
c++ -std=c++17 -fsanitize=address,undefined tests/board_import.cpp "$test_dir/board-config.o" "$test_dir/cjson.o" -o "$test_dir/board-import" -lm
"$test_dir/board-import" "$test_dir/board.json"
c++ -std=c++17 -fsanitize=address,undefined tests/checkpoint.cpp -o "$test_dir/checkpoint"
"$test_dir/checkpoint"
cc -std=c11 tests/storage.c -o "$test_dir/storage"
"$test_dir/storage"

c++ -std=c++17 -fsanitize=address,undefined tests/player_registry.cpp -o "$test_dir/player-registry"
"$test_dir/player-registry"
cc -std=c11 -fsanitize=address,undefined tests/nfc_card_filter.c -o "$test_dir/nfc-filter"
"$test_dir/nfc-filter"

cc -std=c11 -fsanitize=address,undefined tests/nfc_scan_status.c -o "$test_dir/nfc-scan-status"
"$test_dir/nfc-scan-status"

# Exercise the production NVS adapter, including failure and cache-safety paths.
c++ -std=c++17 -fsanitize=address,undefined -I tests/registry_stubs tests/player_registry_storage.cpp main/player_registry.cpp -o "$test_dir/player-registry-storage"
"$test_dir/player-registry-storage"

# Portable rules and complete, validated checkpoints; no serial devices touched.
c++ -std=c++17 -fsanitize=address,undefined tests/game_rules.cpp -o "$test_dir/game-rules"
"$test_dir/game-rules"

# Additive checkoff scenarios and diagnostic-only audio replay parser.
c++ -std=c++17 -fsanitize=address,undefined tests/checkoff.cpp -o "$test_dir/checkoff"
"$test_dir/checkoff"
cc -std=c11 -fsanitize=address,undefined tests/checkoff_audio.c -o "$test_dir/checkoff-audio"
"$test_dir/checkoff-audio"

# Prepared playable-demo states and actual production-rule outcomes.
c++ -std=c++17 -fsanitize=address,undefined tests/demo_fixtures.cpp -o "$test_dir/demo-fixtures"
"$test_dir/demo-fixtures"

# TEST receipts preserve each committed transfer, including net-zero balances.
c++ -std=c++17 -fsanitize=address,undefined tests/demo_receipt.cpp -o "$test_dir/demo-receipt"
"$test_dir/demo-receipt"
