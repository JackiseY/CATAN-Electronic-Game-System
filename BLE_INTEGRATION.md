# iPhone board JSON → WROOM SD → S3 game

## Baseline and scope

Firmware baseline: `kothariansh/Senior-Design`, `integration_completed`, commit
`0d08963078436c165678ed3319471d68fedf75d1`.
The existing desktop Python recognition and iOS CV/MLLM algorithms are unchanged.
The iOS additions are in `board_recognition/App`.

Compared with the previous local firmware (`9628529`), the baseline adds NFC
registration/identity checks, queued audio cues, game checkpoints with two SD
recovery slots, dice animation and a basic BLE board uploader. Its S3 UI used six
built-in layouts and ignored incoming `BOARD:` messages. Its BLE write accepted
only 20 bytes (slot + 19 packed cells), with no separate Robber or original JSON.
This integration connects those previously separate pieces.

## User workflow

1. On iPhone, recognize with Traditional CV or Gemini, review/correct the board,
   verify orientation and Robber, then **Confirm board**.
2. In the JSON preview select **Send to board via Bluetooth**. Grant Bluetooth
   permission, scan and choose **CATAN Board**.
3. Choose **SD slot 1–3** and send. Keep the app in the foreground. Wait for
   **Saved and verified**; a Bluetooth write acknowledgment alone is not success.
4. On S3, choose **Start Game → SD slot 1–3 (phone) → Load / Reload**. Inspect
   the preview, then **Confirm Board**, configure harbors, and register fixed-card
   players before starting the game.
5. A later upload does not replace an active game. Start a new game and reload
   the desired slot. Existing game checkpoints remain separate from board files.

The ordinary JSON export/AirDrop/Save to Files workflow remains available.
iOS share-sheet destinations cannot directly act as an ESP32 BLE file service.
No photo or API key is transmitted over this BLE protocol.

```mermaid
flowchart TD
    A[Photo → CV or Gemini → user corrections] --> B[Confirm board_config_v1 JSON]
    B --> C[Select WROOM and SD slot in iPhone app]
    C --> D[BLE BEGIN → offset-checked chunks → COMMIT]
    D --> E{Length, digest, schema and inventories valid?}
    E -- No --> F[Return error; preserve previous valid board]
    E -- Yes --> G[Write inactive JSON generation; fsync and read back]
    G --> H[Commit metadata; read and validate again]
    H --> I[Saved receipt to iPhone]
    H --> J[S3 requests selected SD slot over UART]
    J --> K[Verify request ID and checksum; preview terrain, tokens, Robber]
    K --> L[User confirms → existing resource distribution and game checkpoints]
```

## Storage and game semantics

Three logical slots each have two recoverable generations: `B1A.JSON`, `B1B.JSON`,
`B1A.MET`, `B1B.MET` (similarly B2 and B3). JSON files contain the exact confirmed
UTF-8 payload, maximum 8192 bytes. The 20-byte little-endian metadata record has
magic, generation, byte length, FNV-1a payload digest and metadata digest. A new
metadata record is written only after the JSON is synced and read back. Loading
selects the highest valid generation and falls back if the newest is incomplete.
No SD formatting or deletion of game checkpoints is performed.

Canonical order is rows 3,4,5,4,3: `r0c0` is S3 `H1`, `r4c2` is `H19`.
Terrain maps hills→Brick, forest→Lumber, pasture→Wool, fields→Grain,
mountains→Ore, desert→no resource. The Robber is independent of terrain/number.
Both receiver and S3 validate terrain counts and the standard token inventory.
Unknown values, duplicate IDs/keys, noninteger tokens, bad orientation/schema,
missing Robber and truncated JSON are rejected before activation.

**Harbors:** `board_config_v1` does not contain harbor locations. Imported boards
clear sample harbor assignments. After confirming the board, use the S3 harbor
editor to enter four generic and five resource harbors, or explicitly continue
without harbors at 4:1. Built-in samples retain editable demo harbors. Assignments
are stored in the game checkpoint, so the phone schema remains unchanged.
Buildings, roads and an in-progress game are not imported from the phone.
See [Game rules, scores, exit and Resume](GAME_RULES.md) for setup and compatibility.

## BLE protocol v1

Service: `CA000000-0000-0000-0000-000000000001` (existing teammate service).
New write characteristic: `CA000000-0000-0000-0000-000000000003`.
Read/notify status: `CA000000-0000-0000-0000-000000000004`.
The old 20-byte write characteristic is intentionally not exposed: it cannot
represent Robber and full JSON. Old browser uploaders must be updated.

All integers are little endian; logical slot is zero-based on the wire.

| Packet | Bytes |
| --- | --- |
| BEGIN | `01`, slot u8, total length u16, FNV-1a digest u32 (8 bytes) |
| DATA | `02`, byte offset u16, 1–241 payload bytes (max 244 bytes total) |
| COMMIT | `03` |
| ABORT | `04` (cannot undo a commit already being saved) |

The iPhone uses writes **with response**, sends only the next acknowledged chunk,
and respects `maximumWriteValueLength(for: .withResponse)`. Offsets must be
contiguous. The receiver abandons inactive receives after 30 seconds on the next
packet; disconnect discards incomplete input. A dedicated task performs JSON
validation and SD I/O, keeping long writes out of the NimBLE callback.

Status is 16 bytes: version u8, state u8, slot u8, error u8, received u16,
expected u16, payload digest u32, saved generation u32. States: 0 idle, 1 receiving,
2 saving, 3 saved, 4 rejected. Errors: 1 protocol, 2 length/offset, 3 checksum,
4 JSON/schema/inventory, 5 SD, 6 busy. A write while saving is rejected by ATT.
The client accepts success only for its slot, full byte count, matching digest
and a nonzero saved generation. Notifications have a read/poll fallback. After a
connection loss during commit, status is uncertain: reload the slot before retry.

This is a trusted-lab prototype with one BLE connection and no bonding. FNV-1a is
an integrity check, not authentication. S3 confirmation is required to start a
game, but nearby compatible BLE clients can replace an SD board slot.

## UART board protocol

Request: `BOARDV1:<slot>:<request-id-8hex>\n`.
Reply: `BOARDV1:<slot>:<request-id>:<generation-8hex>:<robber-index>:<38hex-cells>:<digest-8hex>\n`.
The digest covers ASCII before the final colon. A cell uses terrain in the high
nibble (Brick=0, Lumber=1, Wool=2, Grain=3, Ore=4, Desert=5) and token in the low
nibble (Desert=0). Error: `BOARDV1:ERR:<slot>:<request-id>\n`.
Replies are under the existing 128-byte UART line limit. S3 accepts only its
outstanding slot/request and times out after six seconds. Board changes are
allowed only before gameplay and cannot overwrite placements or an active game.

## Wiring and flashing

WROOM SD: SPI CLK18, MISO19, MOSI23, CS5. PN532: I2C SDA32/SCL33.
S3 TX43→WROOM RX16; WROOM TX17→S3 RX44; common ground, 3.3 V UART logic.
The connected lab WROOM has 4 MB flash; S3 has 16 MB flash and 8 MB PSRAM.
Other boards must use their actual flash/PSRAM configuration.

The S3 main task needs `CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384`: the initial
UI render alone uses about 5.4 KiB of stack in the tested build, exceeding the
IDF default of 3584 bytes. With the default, the display initialized but the
welcome page corrupted the stack and restarted repeatedly. Production console
output stays on USB Serial/JTAG; UART-console diagnostic builds deliberately
disable the WROOM link because both would otherwise use GPIO43/44.

For this display, select **UART1** and use the **UART-labeled Type-C** port to
program the S3. After flashing, switch back to **UART2** for the WROOM link.
The native USB port may not enumerate until its USB/CAN mux is configured.
With one USB-C cable, flash S3 first, power it separately, then connect iPhone to
install the updated app. Normal use needs no phone-to-Mac USB connection.

Activate ESP-IDF **v6.1**, then run `bash tools/build-release.sh` from the repository root. The script uses the full tested configurations in `configs/`; both component lockfiles are committed. Flash the matching `build/release-s3` or `wroom_firmware/build/release-wroom` directory as described in [README.md](README.md). Never use an S3 image on WROOM. This supersedes the old 5.5.5 CI setup and any previously cached SDKCONFIG path.

For iPhone, see `board_recognition/App/README.md`. Regenerate its Xcode project,
select your personal signing team/device, and Run. The Bluetooth permission text
is generated with the project. Secrets remain excluded from the app bundle.

## Verification and limits

Run `bash tools/test-board-integration.sh` from the repository after resolving
WROOM components. These host tests never access connected hardware.


- Both firmware builds and the signed iOS device build compile.
- WROOM and S3 final images were flashed with hash verification. S3 startup
  was verified after increasing its main stack: welcome initialization completed
  with 9856 bytes minimum free in the diagnostic build; the production build
  emitted steady `S3:READY` heartbeats without the previous restart loop.
- WROOM SD removal/reinsertion was hardware-accepted without Reset: ERROR
  on removal and READY after reinsertion/read-write verification. A raw sector
  read now supplements CMD13 so an absent SPI card cannot remain READY.
- Repeated NFC status messages update labels in place rather than rebuilding
  the screen. The user verified the dropdown stays open and SD slot 3 loads
  the stored generation-1 board with Forest/5 and Robber at r0c0.
- After a full power cycle and updated initialization, PN532 acknowledged I2C,
  reported its firmware and completed SAM setup. Startup retries and an address
  probe distinguish an absent reader from invalid command responses. Runtime
  firmware-version checks now recover lost transport; finite RF activation
  retries and a 500 ms scan budget avoid repeatedly aborting unfinished scans.
  The user subsequently verified successful NFC player registration on S3.
- Existing checkpoint and storage harnesses pass.
- New sanitizer-enabled host tests cover malformed JSON, inventory mismatch,
  duplicate keys, explicit Desert null, non-Desert Robber, two-generation SD
  writes, interrupted data/metadata writes, removal and fallback.
- Game import tests cover UART checksum/trailing data, cell mapping, active-game
  rejection, actual resource production blocked by the imported Robber, and
  preservation of terrain/tokens/Robber through the existing game checkpoint.
- Three iOS tests cover digest/header encoding, 20-byte MTU reconstruction of an
  8 KiB payload, limits and receipt validation.
- A real Mac BLE run using the iPhone client code saved a 1032-byte fixture to
  WROOM SD slot 3 and received the verified generation-1 receipt.
- Signed Catan build 3 was installed and launched on the user's iPhone.
  A real iPhone BLE transfer saved and verified 1774 bytes to SD slot 1
  (FNV-1a 383f38ff). After disconnecting the phone, the user loaded slot 1
  on S3 and verified all tokens and the Robber.
- The old S3 board labels used resource abbreviations BR/LU/WO/GR/OR/DE,
  while the phone uses Hills/Forest/Pasture/Fields/Mountains/Desert.
  Board labels now use those full terrain names; hands and trading retain
  Brick/Lumber/Wool/Grain/Ore. JSON encoding and saved files are unchanged.
  A regression test runs the WROOM JSON parser through the S3 importer and
  checks all six terrain meanings. The new S3 image was flashed successfully
  (1,907,856 bytes; flash hash verified). The user subsequently accepted the terrain labels and both CV/Gemini
  Bluetooth workflows on hardware.

Test fixture slot 3 is a synthetic board, not the user's recognized photograph.
Flash read/write logs and test outputs are local under the App's ignored
`.build/ble-integration` directory. Failed full-flash backup attempts are not a
usable backup; the old firmware source remains recoverable from Git.

### S3 programming connection recovery

If automatic reset fails but the UART stream still says `S3:READY`, the
application is running rather than the ROM downloader. In the verified recovery
sequence, the serial port was opened first with DTR/RTS deasserted. The user then
held BOOT, pressed and released RESET, and released BOOT after three seconds.
The live log reported `DOWNLOAD(USB/UART0)` and `waiting for download`.
Flashing through that same open port succeeded; reopening the port before
handshake was avoided. Do not erase flash to troubleshoot a connection.

The board's native USB interface shares a mux with CAN and is not necessarily
available at power-up; see the [manufacturer FAQ](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7/FAQ).
Use the UART Type-C port and UART1 selection for the established flashing path.
Afterward restore the UART2 cable/selection and retain USB power for the display.

## Fixed physical player cards

Player identities are now provisioned separately from joining a game. From the
player screen open **NFC CARD SETUP**, tap each Player 1–4 and scan the physical
card with that number, then review and save. The S3 commits and reads back a
versioned unique four-card map in internal NVS. It survives restarts and SD
removal; normal registration and handoff scans cannot change the mapping.
A wrong seat's card is rejected with its player number. Unbound cards must be
explicitly provisioned. Saving revised bindings clears registration; old game
checkpoints with different identities cannot silently reassign players.

NFC event filtering now suppresses repeated reads of the same held card while
accepting a different UID immediately, and the private-player gate shows live
NFC/link status. Both updated firmware images passed flash hash verification.
Physical provisioning/restart/handoff acceptance is recorded in
[the December 2 review](BLE_REVIEW_2026-12-02.md).
