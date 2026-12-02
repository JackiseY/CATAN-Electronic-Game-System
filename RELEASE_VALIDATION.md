# Complete release validation — December 2, 2026

## Publication scope

The owner accepted the current hardware/game behavior and authorized the complete local version for `main` and `jackie/ios-companion-app` in both `JackiseY/CATAN-Electronic-Game-System` and `kothariansh/Senior-Design`. The existing `jackie/full-game-ui-integration` development branch is synchronized as well. Old main content is not merged over this tree. History-only merge parents retain prior iOS/desktop/integration commits, without replacing the tested files.

Included: S3 and WROOM firmware, iOS CV/Gemini/BLE source, desktop Python CV, required sound/image/font resources, configuration snapshots, lockfiles, build/setup scripts, tests and English documentation. Excluded: local secrets, signing data, generated Xcode projects, downloaded frameworks, build caches and scratch files.

This publication preparation updates documentation/configuration/verification tooling. It does not alter the tested game, NFC, SD, UART, display, audio or App runtime implementations.

## Checks executed before publication

| Check | Result / scope |
| --- | --- |
| Complete staged-file credential/artifact scan | Passed; common key/private-key patterns and forbidden local paths checked without printing credential values |
| App public-source tests | Passed allowlist, secret detection/redaction and symlink rejection |
| Clean S3 firmware build | Passed ESP-IDF v6.1; 1,945,360-byte app, 38% free in 3 MB partition |
| Clean WROOM firmware build | Passed ESP-IDF v6.1; 896,144-byte app, 42% free in app partition |
| Configuration reproduction | Both generated SDKCONFIG files exactly match captured tested configurations |
| Clean unsigned iOS Release build | Passed; project regenerated from public scripts and checksum-verified OpenCV 4.12.0 |
| App bundle inspection | Required resources/20 templates present; no private config or environment files packaged |
| Firmware host suite | Passed JSON/import/storage, NFC filtering/status, fixed-card NVS errors/read-back, checkpoint and game-rule regressions |
| Checkpoint validation | Passed 23 invalid-input cases, bounded transactional parsing and version checks |
| Game simulation | 1,407 deterministic transitions conserved resources and round-tripped validated checkpoints |
| LVGL workflow suite | Passed harbors, Robber card gate, exit/cancel/save failure/timeout/ack, Resume and terminal victory |
| Desktop Python suite | 34 tests passed from the clean staged-source export |
| BLE protocol XCTest | Three existing packet/header/receipt tests passed on macOS, now included in CI |
| iOS offline suite | 110 model/Gemini contract checks, native CV, image preparation, storage, geometry and mocked network tests passed |

Clean builds used an export of the staged Git index, without local build outputs or signing configuration. Cached lockfile-resolved ESP components and the checksum-verified OpenCV archive were reused; this was not a test of downloading every dependency on a new network. Binaries can differ in build metadata across paths/checkouts; these are reproducible source/configuration checks, not a claim of bit-identical artifacts.

The first desktop run was prevented from creating test output by the filesystem sandbox; the same staged sources passed all 34 tests in the writable clean export. There was no desktop runtime fix for that environment restriction.

## Hardware acceptance and remaining limits

The owner reported that the complete newly flashed game behaved as expected before requesting this publication. Earlier user tests accepted SD removal/reinsertion and board reload, NFC registration with distinct cards, fixed identity provisioning, and CV/Gemini Bluetooth transfer to the SD slots. Hardware was not reflashed during publication checks.

These checks do not establish that every possible game sequence or hardware fault is covered. Cloud tests mock responses and do not use a real API key. Lighting/blur fixtures are regression samples rather than a held-out recognition benchmark; the blurred fixture still includes a terrain misclassification, so user review remains required. A clean unsigned App build does not renew a Personal Team provisioning signature.

The game uses `CATAN2` checkpoints; older unversioned game saves are rejected. Fixed NFC bindings in S3 NVS and board JSON on WROOM SD are separate. BLE remains unauthenticated trusted-lab transport. See [README.md](README.md), [GAME_RULES.md](GAME_RULES.md) and [BLE_INTEGRATION.md](BLE_INTEGRATION.md).

## Remote checks

Local checks above precede publication. GitHub Actions runs independently after each push; consult each repository's Actions page for the actual remote result. This file does not predeclare CI success.
