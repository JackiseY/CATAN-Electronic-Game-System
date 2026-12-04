# CATAN Electronic Game System

Complete educational prototype: an iPhone recognizes a CATAN board, sends confirmed JSON over Bluetooth to an ESP32-WROOM, and stores it on microSD. An ESP32-S3 touchscreen loads the board and runs the game with fixed NFC player identities, scoring, trading, the Robber, and save/resume.

The complete release, including the playable TEST mode, is on **main** in both repositories. It includes the iOS app, matching firmware and desktop sources. The existing `jackie/ios-companion-app` and historical `integration_completed` branches are not needed to install this release; use `main` for the latest complete version.

## Clone the complete release

```sh
git clone --branch main https://github.com/JackiseY/CATAN-Electronic-Game-System.git
cd CATAN-Electronic-Game-System
```

Alternatively clone `https://github.com/kothariansh/Senior-Design.git`. Both repositories receive the same release commit. Record `git rev-parse HEAD` when reproducing a result. A fork does not automatically synchronize future pushes; collaborators must fetch/pull the desired branch themselves.

## Repository map

| Path | Purpose |
| --- | --- |
| `main/`, `components/` | ESP32-S3 touchscreen, game engine, NFC identity registry and checkpoints |
| `wroom_firmware/` | ESP32-WROOM BLE receiver, SD storage, PN532 reader, audio and UART |
| `board_recognition/App/` | Native iOS app, on-device OpenCV, Gemini client, review and BLE export |
| `board_recognition/catan_cv/` | Python/OpenCV desktop recognition CLI |
| `configs/` | Full ESP-IDF configurations captured from the tested firmware builds |
| `tests/`, `tools/` | Host regression tests and reproducible firmware build entry point |

## Hardware and connections

Tested display: Waveshare ESP32-S3 Touch LCD 7, 16 MB flash / 8 MB octal PSRAM. Controller: ESP32-WROOM with 4 MB flash. Use the configuration appropriate to these boards; a different display needs its own panel/pin configuration.

| Device / signal | Connection |
| --- | --- |
| PN532 I2C SDA / SCL | WROOM GPIO32 / GPIO33 |
| PN532 VCC / GND | Tested at 3.3 V / common ground; select I2C mode before powering up |
| microSD CLK / MISO / MOSI / CS | WROOM GPIO18 / GPIO19 / GPIO23 / GPIO5 |
| S3 TX / WROOM RX | GPIO43 → GPIO16 |
| WROOM TX / S3 RX | GPIO17 → GPIO44 |
| Audio DAC | WROOM GPIO25 → existing amplifier input |
| UART reference | Common ground; 3.3 V logic |

Use the S3 **UART-labeled USB-C** connector and **UART1** switch position for flashing. Return the switch to **UART2** for the WROOM connection. Keep adequate separate USB power for the display; the UART ribbon alone was not a reliable supply in the lab. Release BOOT after programming. If the screen stays black in download mode, reset the S3; if necessary fully remove both USB and ribbon power before reconnecting without pressing BOOT.

## Build and flash both firmwares

Install Git, Python and [ESP-IDF v6.1](https://github.com/espressif/esp-idf/tree/v6.1). The tested IDF commit is `fff9895c82d744c7237be8847347bdd1b07c6643`. Install its `esp32` and `esp32s3` toolchains using the ESP-IDF installer, then activate that installation's `export.sh` in your shell. The component manager downloads pinned dependencies on the first build; keep both `dependencies.lock` files.

From the repository root:

```sh
# Run after activating ESP-IDF v6.1. Builds only; does not touch devices.
bash tools/build-release.sh

# Replace each example port with the independently identified board's port.
idf.py -B build/release-s3 -p S3_PORT -b 115200 flash
(cd wroom_firmware && idf.py -B build/release-wroom -p WROOM_PORT -b 115200 flash)
```

`tools/build-release.sh` copies the tested configuration into each new build directory. It refuses to replace a different existing configuration: remove that release build directory or choose a fresh checkout when switching configurations. It does not erase flash. Do not interchange S3/WROOM binaries or erase NVS to troubleshoot a serial connection. S3 fixed card bindings live in NVS; board JSON and the game checkpoint live on WROOM microSD.

The root `sdkconfig` also matches the tested S3 build. The release script is preferred because it avoids old cached SDKCONFIG paths. S3 needs the 16 KiB main-task stack, internal LVGL task stack, correct PSRAM settings and custom 3 MB app partition included here.

## Install the iPhone app

Requires macOS, Xcode with an iPhone SDK, an Apple signing team, and an iPhone running iOS 17 or later. Local device verification used Xcode 27.0. From the repository root:

```sh
cd board_recognition/App
bash Scripts/setup_dependencies.sh
open BoardRecognition.xcodeproj
```

The setup script downloads checksum-pinned OpenCV 4.12.0 and generates the Xcode project. In Xcode select your own Team and a unique bundle identifier, select your connected iPhone, and Run. Enable Developer Mode and trust your developer account on the device if prompted. Personal Team installations need periodic re-signing/reinstallation (typically seven days). Bluetooth operation itself does not require a USB connection to the Mac.

See [App setup, tests and Simulator instructions](board_recognition/App/README.md). Generated projects, signing profiles and downloaded frameworks are intentionally not committed.

## Play from a phone photograph

1. Recognize with Traditional CV or Gemini. Review calibration, orientation, all 19 terrain/token values and the Robber; correct uncertain results before confirming.
2. Open JSON export → **Send to board via Bluetooth**, connect to **CATAN Board**, select SD slot 1–3, and wait for **Saved and verified**.
3. On S3 select **Start Game → SD slot → Load / Reload → Confirm Board**. Configure the physical board's nine harbors, or explicitly select the simplified no-harbor / 4:1 option. The phone JSON does not supply harbors.
4. On first use open **NFC CARD SETUP**. Bind each labeled physical card to Player 1–4, review, and save fixed bindings. These identities survive restarts. Add each participating player using that player's own card; later private-player handoffs require the same card. Move a held card away before tapping again.
5. Complete initial placements, then play. Public scores, private development cards, Longest Road (including loops/branches/blocking), Largest Army, Robber/discards and the current-player victory check are handled by the game.
6. Use **EXIT** for a confirmation with Cancel, Save & Exit, or Exit Without Saving. Save & Exit returns home only after the storage acknowledgment. **Resume** loads the saved game. Exit Without Saving does not delete earlier autosaves.

See [complete game behavior and save compatibility](GAME_RULES.md) and [BLE/storage protocol and hardware troubleshooting](BLE_INTEGRATION.md). Old unversioned game saves are rejected; start a new game. Fixed card bindings and SD board files are separate and remain usable. The game format is `CATAN2`.

## Playable checkoff demonstration

Welcome → **TEST** opens five categories with 86 independently selectable demo
entries. Each prepares a consistent RAM fixture. The presenter performs the real
purchase, trade, placement, roll, discard or NFC approval through the normal game
controls. Each actual result is frozen and stays open until **CLOSE** returns to
the same TEST category and scroll position. Receipts list each committed resource
transfer, starting/ending balances, relevant piece/card/dice changes and hardware
evidence. TEST trade previews show holdings, requested quantities and shortages
before approval; normal-game hand privacy remains unchanged.
START GAME / RESUME retain the full game. Demo fixtures never overwrite SD saves
or fixed NFC bindings; EXIT TEST is available during every scenario.

See [playable demo instructions, complete requirements/case mapping, 45-minute
route, known limitations, build and flash procedure](docs/CHECKOFF_TEST_MODE.md).
There is no device PASS/report-score workflow. Missing capabilities (manual
transfer and distinct scan/trade assets) and simulated diagnostics are explicit.

The `main` branch includes both the full game and this playable TEST mode; no
separate integration, iOS or demo branch is required. Build and flash both firmware
targets from the same checkout. Both boards received the playable firmware, and its five-category UI
was confirmed on hardware. A subsequent S3 TEST-message dispatch fix restored
physical sound playback and card registration. A follow-up result-page stack
reduction passes host/UI tests and compilation. Physical checks confirmed timeout
results, sound playback, four-card registration and the previous timed return.
The manual-CLOSE receipt update changes only S3 firmware. On December 3, 2026,
the presenter flashed the update, restored the PCB connection, and reported normal
operation with no issues found in the checks performed. This is a physical spot
check, not certification of every scenario. WROOM firmware and wiring are unchanged.
See the demo notes for verification limits. The earlier checklist firmware
is superseded by this playable implementation; previous full-game release
acceptance below does not certify the new demonstration.

## Desktop Python recognition

```sh
cd board_recognition
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-lock.txt -r requirements-dev.txt
.venv/bin/python -B -m catan_cv recognize \
  --image testing_images/our_board/with_number/number5.jpg \
  --output outputs/example
```

The recorded desktop environment is Python 3.15 with the pinned NumPy/OpenCV/Pillow versions. See [desktop CLI and manual calibration](board_recognition/README.md) for other environments and limitations. The desktop pipeline remains Python; iOS uses native OpenCV. Inspect overlays and manually review results rather than treating predictions as ground truth.

## Credentials and configuration

No secret is needed for CV, BLE, firmware builds or automated mocked tests. Gemini requires **your own API key entered in the app at runtime**; it is kept in the current session and is not included in exports, SD files or firmware. `Resources/GeminiConfig.example.json` is placeholder documentation, not an app credential loader. The current app does not read `.env`; do not create one for an iOS build. The historical [legacy Gemini notes](board_recognition/LEGACY_GEMINI_README.md) are not the supported cloud installation path; use the iOS Gemini workflow.

`.gitignore` excludes local environment files, keys/certificates, provisioning profiles, generated builds and user-specific Xcode data. Run the staged credential check before publishing. Never add a real API key to YAML or a shared app bundle. GitHub Actions uses no Gemini credentials.

## Verification

After building both firmwares (which resolves cJSON and LVGL):

```sh
bash tools/test-board-integration.sh
bash tools/test-game-ui.sh
python3 tools/check-publication.py                 # scans tracked/staged release contents
(cd board_recognition && .venv/bin/python -m unittest discover -s tests)
```

The host suites exercise JSON/BLE board contracts, storage interruption/recovery, NFC filters and fixed identity persistence, game rules, invalid checkpoints, full-game resource conservation and the real LVGL UI with mocked UART/NVS. They do not flash or open hardware. Full iOS native, model and mocked-network tests are documented in the App README. CI builds both firmware targets and runs host/iOS contract checks.

The owner reported successful physical acceptance of the complete updated game on December 2, 2026, following earlier SD hot-swap, fixed NFC card, CV/Gemini BLE and display tests. Automated checks and user-reported hardware acceptance are distinct; review [release validation](RELEASE_VALIDATION.md) for the publication checks.

## Scope and attribution

This is an unofficial educational CATAN base-game prototype. Explicit no-harbor setup is a simplified option. BLE is a trusted-lab, single-connection service without bonding/authentication; integrity checks are not access control. Recognition depends on image quality and the supported board artwork. Other provider tiles are placeholders; Gemini is the implemented cloud workflow.

CATAN artwork/names and provider logos belong to their owners. OpenCV and Tinos license texts are included with the App resources. Public visibility is not a new license for project or third-party assets; no new project-wide redistribution license is asserted. Historical audit documents retain their original scope and should not override the current setup and game documents above.
