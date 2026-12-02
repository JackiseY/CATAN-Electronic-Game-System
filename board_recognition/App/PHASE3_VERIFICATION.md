# Number correction, manual calibration, and JSON sharing

Date: November 19, 2026. Changes are limited to board_recognition/App.

## Reported problems and fixes

The number picker was disabled when a tile was classified as Desert. The editor now always offers the ten allowed numbers and No number / Unknown. Terrain changes no longer silently erase the selected number. A Desert with a number displays an explanation and cannot be saved until either the terrain or number is corrected. Predictions remain immutable; edits affect only the draft. Robber placement never clears the underlying number.

A small six-point fit residual did not establish that the internal land grid aligned. Manual geometry now attempts sea-frame-only artwork refinement, retaining the user's chosen starting corner through the closest cyclic rotation. A large disagreement with the detected outer corners is rejected. Harbor coverage rotates with the refined frame. If artwork matching is unavailable, long, parallel image edges must support at least four sides of at least 15 land hexes. Edge matching allows 16 canonical pixels of border offset and requires 60% overlap; it does not rely on arbitrary texture near the expected boundary. This is a geometric check, not an accuracy guarantee for other board editions or severe lighting/occlusion.

PhotoCoordinates.swift provides one aspect-fit rectangle for both taps and displayed markers, explicitly removing letterbox offsets. Points outside the photograph are ignored. The editor draws a connecting outline and a small red target, with the point number offset above it. Failed recalibration clears the old in-memory board and previews so it cannot be confirmed as the new result.

The bottom tab and provider screen are now labeled MLLM.

## Confirmation and file contract

1. Review the board, correct terrain/numbers/Robber, and resolve the existing orientation and inventory requirements.
2. Tap Confirm board. The confirmed revision's complete JSON opens automatically.
3. Tap Name the file and export. Enter a filename; .json is added exactly once.
4. Back returns to the JSON preview. Export creates the file and opens the native iOS share sheet.
5. View JSON can reopen the same confirmed revision. An edit invalidates confirmation and requires a new reviewed export.

The share item is a local file URL, not JSON text. The file contains exactly the UTF-8 JSON shown in the preview, with the existing board_config_v1 schema, 19 tile IDs, terrain, number (explicit null for Desert), orientation, revision, board ID and robber_tile_id. Diagnostics and API keys are excluded. The payload remains within 8 KiB. Filenames reject path separators, control characters and invalid names. Unique staging directories prevent overwriting a previously shared revision. Temporary files are retained for the system share activity to read; app temporary storage may be reclaimed by iOS.

The system offers the sharing destinations available on the device. This implements file preparation and system sharing, not a custom BLE/GATT connection to ESP32. Real device-to-device delivery and the later ESP32 receiver still require integration testing.

## Regression coverage

- Model and file tests: every allowed number after Desert correction; nil handling; invalid/unconfirmed revisions; JSON round-trip; exact preview/file equality; filename validation; unique file staging; preserved schema; coordinate round-trips for portrait and landscape letterboxing.
- Native hosted tests: number5 without full-board reference, wrong boards, cropped harbor/land, safe outer trim, repeated native errors, recovery, perturbed manual corners, preserved cyclic orientation, invalid edge-midpoint selection, and stale-board clearing after failed recalibration.
- Native fallback test: a correctly calibrated canonical sample must pass without artwork matching; a translated grid and edge-midpoint calibration must fail.
- UI tests: all number buttons, terrain correction, save/reopen, Robber and orientation review, automatic JSON preview, naming/Back, native share sheet, and six real screen taps followed by CV and a tile crop. Export tests use an isolated synthetic board to exercise inventory validation; this is not recognition ground truth.
- Existing provider navigation, manual guide, sample review/undo, installed icon, and large-text checks remain in the UI suite.

Commands and artifacts are under Scripts and .build/phase3. No live Gemini request or external message/file delivery is performed by these tests.

Reference: [Apple UIActivityViewController](https://developer.apple.com/documentation/uikit/uiactivityviewcontroller/).

## Observed results

- Final Simulator run: 10 hosted native regression tests and 7 UI tests passed (FinalTests.xcresult).
- 101 Swift model/API/file/coordinate contract checks passed; no live API call was made.
- Persistence and image preparation checks passed; nine development photos retained 19/19 terrain and number agreement with the unchanged desktop pipeline. This is implementation parity, not measured recognition accuracy.
- Manual fallback cases passed: valid canonical alignment accepted; translated grid and edge-midpoint selections rejected.
- The Simulator UI generated Meeting board.json (1,774 bytes). The actual staged file was decoded and checked for 19 tiles, the manually corrected r0c0 number 2/forest, Desert null, and r4c2 Robber. Repeated sharing created separate files. No recipient was contacted.
- Simulator and unsigned iPhone builds succeeded. All 19 recorded desktop source/config/test hashes remained unchanged.
- Screenshots of the manual tile crop, number buttons, JSON detail sheet and native share sheet were visually reviewed. The manual crop contains the intended hex center and token, not a three-hex junction.

Physical iPhone delivery and direct ESP32 BLE remain unverified. The new export screens were visually inspected in light appearance.
