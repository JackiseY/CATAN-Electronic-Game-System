> Historical review taken before the final game-rules upgrade. Follow [GAME_RULES.md](GAME_RULES.md) and [RELEASE_VALIDATION.md](RELEASE_VALIDATION.md) for current behavior and release checks. Earlier manual-scoring/winner limitations below are superseded.

# Catan integration review — December 2, 2026

## Scope and observed results

Reviewed the iOS export/BLE path, WROOM JSON/storage/NFC/UART path, and S3
board import, player identity, setup, authorization and checkpoint path.
This is a targeted source review and regression run, not a claim that every
possible game state or hardware fault has been exhaustively verified.

The user accepted SD removal/reinsertion and subsequent board loading,
registration of multiple NFC cards, and actual iPhone CV and MLLM board uploads.
The S3 full terrain labels were also accepted. Terrain serialization was already
correct; the confusing labels were resource abbreviations, now replaced with
the app's full terrain names. Hands/trading continue to use resource names.

## NFC handoff investigation

At the reported Player 3 gate, only Player 3's card should unlock access.
The captured WROOM log showed a detected card followed by ERROR, a subsequent
card followed by SCAN, and then BUILD. The user confirmed successful access.
Opening the diagnostic serial connection also restarted WROOM once. Therefore
that recovery alone does not isolate the original failure to debounce versus
a transient reader fault; it must not be reported as proof of one sole cause.

Two concrete weaknesses were addressed:

- A single global held-card latch suppressed a different UID until a no-card
  interval was observed. The new filter emits a changed UID immediately,
  suppresses a continuously held identical UID, and rearms after removal.
- The private-access gate did not display hardware status. It now shows WROOM,
  SD and NFC status without rebuilding the page on every heartbeat, alongside
  explicit instructions and a specific wrong-player/unbound-card message.

## Fixed physical Player 1–4 cards

The previous design assigned cards per game according to the selected seat.
The new design separates persistent physical identities from game participation.

1. Choose a board, then open **NFC CARD SETUP** on the player screen.
2. Tap Player 1 and scan the physical card labeled 1; repeat for 2, 3 and 4.
3. Review all four bindings, then select **SAVE FIXED BINDINGS**.
4. Add only the players joining this game. Each seat accepts only its fixed card,
   regardless of the order in which players join.

The complete unique mapping is a versioned blob in S3 internal NVS. Saving
commits and reads it back; startup reloads it. No automatic NVS erase is used.
It is independent of removable SD storage. Merely scanning a card during a game
cannot reassign its number. Changes require explicit setup/review/save while in
registration, clear the current player selection, and do not alter board slots.
Old game checkpoints with a different mapping are rejected rather than silently
changing ownership. Start a new game after first provisioning these fixed cards.
The application cannot read handwritten numbers: the operator must present the
correct physical card during the one-time setup.

## Regression evidence

- Existing App offline suite passed: 110 model/Gemini contract checks; draft
  storage/isolation/corruption; image size, EXIF and downsampling; publication
  exclusions; geometry rejection; mocked Gemini network/error/key-redaction tests.
  No live cloud API call or credential upload was made by this review.
- `number5` fixture: 19/19 terrain and 18/18 visible tokens; no accepted incorrect
  token. Severe blur still produced 18/19 terrain and 14 accepted tokens, so CV
  remains a reviewed estimate rather than guaranteed recognition in all photos.
- Host ASan/UBSan tests passed for JSON validation, two-generation SD recovery,
  UART corruption, all-six terrain semantics, game import and checkpoints.
- Added tests passed for fixed identity serialization, duplicate/invalid card
  rejection, out-of-order joining, full three-player snake setup starting with
  Player 3, turn handoff, compatible saved-game recovery and rejection after
  explicit rebinding.
- NFC filter tests passed for held cards, rapid A/B/A swaps, short missed reads,
  removal/retap, 7-byte UIDs and timer wraparound.
- Both firmware builds passed, and both images were flashed with hash verification. Final hardware acceptance of
  fixed-card provisioning, persistence and later turn handoffs is pending.

## Remaining boundaries

- NFC UID matching is table-level identity checking, not cryptographic card
  authentication. BLE board transfer is still intended for the trusted lab;
  bonding/authenticated provisioning is not implemented.
- Imported board JSON has no harbor assignments; imported-board bank trades use
  4:1. Longest Road is manually adjudicated and winner detection is not automated.
- Legacy game checkpoint decoding performs limited semantic validation. Its
  checksum detects accidental corruption but is not authenticity protection;
  comprehensive validation of every restored rule-state field remains future work.
- Host tests cannot replace physical brownout, intermittent wiring and long-run
  RF tests. The present successful NFC retry does not prove those faults absent.

Local logs are in the ignored `board_recognition/App/.build/ble-integration/`
directory. No repository push, API-key change, or desktop CV change was made.

## Post-flash black-screen diagnosis

After the fixed-card update, S3 initially remained black. Its ROM log explicitly
reported `boot:0x0 (DOWNLOAD(USB/UART0))` and `waiting for download`; the game
had not started. ROM register reads showed GPIO0 input low, GPIO0 output disabled
and the software force-download flag clear. Toggling DTR did not raise GPIO0.
The user then disconnected USB and the UART2 harness, left the board unpowered
for ten seconds, and powered it from UART Type-C without holding any button.
The user confirmed that Catan appeared. This verifies that the flashed image
can boot; the exact electrical/mechanical reason for the earlier low BOOT level
was not isolated. Do not attribute it conclusively to a stuck button or cable.


## Fixed-card scan interruption and EN recovery

During provisioning, Player 1 bound successfully, then both Player 2's card
and the already-bound Player 1 card produced no visible response. The captured
WROOM log contained the first detection, the S3 SCAN command and completed audio,
but no subsequent valid detection before the user's EN reset. The console also
contained blocks of 0xFF bytes; these alone do not establish a power fault.
After EN reset, the user confirmed all four cards could be bound. The log shows
reader initialization followed by further detections and SCAN acknowledgments.

This supports a transient runtime/reader/transport problem rather than a
consistently broken fixed-seat binding rule. EN resets several subsystems at
once, so the exact cause (reader state, I2C/transport, event filtering, or a
hardware transient) remains unisolated. An initial I2C timeout recovered before
the successful Player 1 scan; it is not proof of the later failure's cause.
NFC READY currently reflects initialization and periodic firmware-query health,
not proof that a card scan completes. No claim of a permanent recovery fix is
made. The unflashed NFC:ARM experiment was shelved pending causal evidence.

The UI status strings are now NFC: READY and NFC: OFFLINE, consistent with other
peripheral labels. Physical provisioning and explicit Save Fixed Bindings are user-confirmed.
The status-label S3 build was flashed successfully with hash verification; NVS
was not erased. Restart persistence, the visible uppercase labels and subsequent
turn-gate acceptance still require confirmation. WROOM firmware was not changed.
Flash log: /tmp/catan-nfc-status-flash.log.


## Recurrence after status-label update: diagnostic firmware

The user confirmed the uppercase NFC label, but both player registration and
card setup again ignored cards. Pressing WROOM BOOT still played the local dice
sound while the display continued to show READY. This establishes that at least
the button/audio tasks remained operational; it does not prove the NFC loop or
UART event path healthy.

A diagnostic-only WROOM build was compiled and flashed with hash verification.
It records NFC task stage/age, loop/read/emitted/suppressed/missed-read counters,
completed health queries, and incoming S3 heartbeats every five seconds. It does
not log UIDs or change scan, debounce, binding or recovery policy. S3 and its NVS
were not flashed. Flash/reopening the console restarted WROOM, so a new failure
must be reproduced; the reset itself is not evidence of a fix.
Startup had an invalid ACK, then retried successfully. At 10.98 seconds the NFC
loop and S3 heartbeat counters were advancing. Awaiting the user's next two-card
test. Logs: /tmp/catan-nfc-diag-flash.log and /tmp/catan-nfc-diag-v2-live.log.


## Scan-result classification and recovery update

The diagnostic reproduction recorded hundreds of advancing scan-loop iterations
and S3 heartbeats with zero valid reads, zero emitted UIDs and zero suppressions.
The previous inference of a stopped task is therefore not supported by this
capture. The failure occurs before any usable UID reaches player binding.
The old boolean API did conflate failed PN532 exchanges with valid no-target
responses; firmware-version health checks could continue advertising READY.

The reader now classifies CARD, EMPTY and FAULT separately. EMPTY requires a
complete validated D5 4B 00 response. A fault does not rearm held-card debounce.
Three consecutive scan faults publish OFFLINE and retry reader initialization
after a 1.5-second delay; a valid scan response is required before publishing
READY. Normal empty scans do not trigger recovery, and firmware-version checks
do not erase scan failures. Exchange errors retain ACK/response/write phase
labels without exposing card UIDs. Protocol reference: NXP UM0701-02,
https://www.nxp.com/docs/en/user-guide/141520.pdf (InListPassiveTarget and abort).

Host ASan/UBSan integration and new fault/empty-response recovery tests passed.
The original WROOM sdkconfig build passed and was flashed with hash verification.
S3, fixed-card bindings and SD board files were unchanged. Startup retried one
I2C probe timeout, then valid no-target scans advanced about 14 times per second.
The underlying intermittent PN532/transport failure and hardware card acceptance
remain under investigation; startup recovery alone is not proof of resolution.
Logs: /tmp/catan-nfc-recovery-tests.log, /tmp/catan-nfc-recovery-flash.log,
/tmp/catan-nfc-recovery-live.log.


### Captured fault after a valid card

In the recovery build's live log, the first valid card at 55.132 s was followed
by three consecutive response-phase faults at 55.772, 56.322 and 56.882 s.
Reader reinitialization then completed. This sequence repeated; one response
failed checksum/postamble validation at 65.962 s. At 75.742 s a card was detected
and S3 acknowledged it with SCAN, followed by an IDF I2C software timeout at
76.002 s. A later recovery again detected a card and received SCAN at 80.212 s.
Thus automatic recovery is exercised, but it has not eliminated recurring
PN532/I2C communication faults. These faults can occur before a SCAN sound, so
audio playback alone is not established as their cause. Wire/power integrity,
controller timing and reader state remain candidates; no physical cause has
been proven. Current repeated responses without a card are valid EMPTY frames.

The user's report that joining requires setup again is tracked separately.
Source inspection confirms a successful save performs NVS commit and readback;
flashed S3 ranges exclude NVS at 0x9000. Actual stored-card presence remains to
be checked from the untouched setup display. Do not assume operator error or
silently rebind labeled cards.


## Fixed-card save returns to welcome screen: cache-unsafe UI stack

User observed four successful card bindings, followed by a screen flash and
return to the welcome page on SAVE FIXED BINDINGS. Subsequent setup showed no
saved identities. WROOM logs for this reproduction show successful UID delivery
and continued healthy scans, separating this failure from the earlier I2C fault.

Code review found that the LVGL task explicitly requested a PSRAM stack while
its save callback called NVS directly. The deployed S3 configuration disables
PSRAM XIP. ESP-IDF's cache-disabling flash path asserts
`esp_task_stack_is_sane_cache_disabled()`; the UI's external stack violates that
requirement. This is a confirmed implementation defect and a strong explanation
of the observed reset; an S3 crash backtrace was not captured for that event.

Changes:
- Allocate the existing 12 KiB LVGL task stack in internal RAM. Display buffers
  remain in PSRAM.
- Reject unsafe NVS callers before initialization or writes, report NVS operation
  and error names, and log successful commit/read-back without card UIDs.
- Surface startup-load and save errors in the card setup flow. Keep the existing
  rule that the in-memory registry updates only after successful verified save.
- Do not erase NVS automatically or change the partition layout.

Validation: S3 firmware build passed. Host integration checks passed, including
new tests of the actual registry storage adapter with injected unsafe-stack,
initialization, write, commit, corrupt-record and read-back mismatch cases.
These host tests do not emulate hardware cache behavior or prove power-cycle
persistence. Device acceptance still requires save without reset, four BOUND
identities after cold boot, and fixed-card player registration.

## PN532 wiring isolation measurements

User measured VCC near 3.29 V with and without a card. During the offline fault,
SCL measured about 0.05 V and SDA about 3.27 V, consistent with failure logs.
After powering down and separating both signal wires, both module-side and
WROOM-side signals measured about 3.3 V. After reconnecting and powering up, the
reader stayed READY and delivered four setup cards. The power cycle confounds
attribution: this does not prove a permanent short, damaged module, or a fully
resolved transport issue. No supply change or further WROOM firmware change was
made in this isolation/save investigation.


### Save-fix deployment and post-flash black screen

The internal-stack S3 build flashed successfully with esptool hash verification
(application size 1,932,144 bytes). On returning to UART2, the user reported a
black screen, also after pressing RESET. A UART1 boot capture explicitly shows
`rst:0x1 (POWERON),boot:0x0 (DOWNLOAD(USB/UART0))` followed by
`waiting for download`. Thus this observed black screen is ROM download mode,
not evidence of an application-startup crash. The listener was closed and a
complete S3 power cycle with UART harness disconnected was requested. No extra
firmware flash or NVS erase was performed. Save/persistence acceptance remains
pending until normal boot is restored.
