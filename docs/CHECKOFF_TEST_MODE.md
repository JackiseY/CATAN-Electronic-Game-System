# Playable checkoff demo — December 3, 2026

Welcome → **TEST** prepares a starting position; the presenter performs the action
using the full game's real buttons, confirmation callbacks, card gates and rules.
The result is frozen after the action finishes and stays visible until the
presenter taps **CLOSE**, which returns directly to the same category and scroll
position. The fixed CLOSE button remains outside the scrollable details. Late
NFC/UART events, background taps, sound completion and idle timers cannot dismiss
or rewrite it. **EXIT TEST** during an unfinished scenario shows a cancellation
receipt (including any already committed steps); CLOSE then returns to the menu.
**RETURN HOME** restores the original game. START GAME / RESUME retain normal play.

The receipt update is S3-only. No WROOM code, UART protocol, pin assignments,
NFC driver, audio assets, SD implementation, iOS app or board configuration changes.
The rules engine has an optional observer attached only to TEST fixtures; it records
committed resource changes without changing validation, payment, RNG or approval rules.

This revision replaces the earlier checklist UI and is included alongside the
full game on `main` in both `JackiseY/CATAN-Electronic-Game-System` and
`kothariansh/Senior-Design`. It was developed on `jackie/checkoff-test-mode`, based
on stable commit `650312932627d7e2cbed41fe126313b34be96342`. Both
boards received the playable firmware and the five-category UI was confirmed.
Hardware testing exposed an S3 receive allowlist omission: `TEST:` acknowledgments,
card events and audio telemetry were dropped while ordinary NFC READY passed.
The dispatch fix passed host/UI regression and S3 compilation and was flashed to
S3 with digest verification and byte-for-byte unchanged NVS. The presenter then
confirmed physical sound playback and card registration working.

Follow-up testing exposed a return to the welcome screen when showing an outcome,
also reproducible with the WROOM acknowledgment timeout. The Xtensa build allocated
11,680 bytes in the nested render/result/evidence functions alone against a 12,288
byte LVGL task stack. Separating normal-game rendering from TEST rendering reduces
those TEST frames to 4,112 bytes without changing the normal rendering body or task
stack configuration. Host/UI regression and compilation pass. The fix was flashed
with digest verification and unchanged NVS; the presenter confirmed that the same
disconnected-WROOM timeout now shows ACTUAL OUTCOME and returns to the TEST menu.
After restoring UART2 RXD, the presenter also confirmed sound playback, registration
of all four physical cards, and automatic return to the TEST menu working normally.
This verifies those paths; the remaining demo scenarios still need their own TA run.
No crash backtrace was available from the USB console.
Build both targets for a fresh installation.

## Presenter instructions

1. Use matching S3 and WROOM demo firmware, normal UART2 interconnect, PN532 and
   speaker. Keep all cards away from the reader before starting each scenario.
2. Welcome → TEST → select a category and scenario. Read the instruction across
   the top. Where identification is requested, present the labeled player's card.
   Normal once-per-turn identification is reused, not replaced with fake scans.
3. Perform the action on the normal screen. For example, **Buy Development Card**
   opens P1's gate/turn with one wool, grain and ore. Identify P1, select
   **BUILD & EXPAND → DEVELOPMENT → CONFIRM**. The card comes from the actual deck.
   Its name, payment and deck count are displayed until you tap CLOSE.
4. **Full Robber Sequence (forced 3+4)** starts before the roll. Press ROLL DICE,
   identify P2 and return four lumber, identify P3 and return four wool, then
   identify P1, move to H1 and choose P2 for the theft. It cannot finish at the
   animation or first discard. The other Seven entry now also continues through
   movement and any eligible theft before showing a final receipt.
5. Read the outcome, then the chronological exchanges (who gave what to whom).
   Scroll for the proposal, step details and all participants' starting/ending
   Brick/Lumber/Wool/Grain/Ore balances; `*` marks changes. The bank is included
   when involved. Piece supply, deck/card changes, robber destination, production
   entitlements and stock/robber-blocked payouts appear when relevant. Sound-only
   results say no resources exchanged and omit unrelated balance tables.
6. TEST player trades show both holdings and offers, and report exact shortages
   before approval. TEST bank trades show the ratio, qualifying owned harbor,
   bank stock and cost. An invalid proposal can still be submitted for a rejection
   demonstration; the original validator remains authoritative. Normal gameplay
   never displays the partner's private hand. Purchases retain real site selection
   and confirmation before payment; multi-step development/robber actions remain
   playable. Rejected or canceled actions are not described as completed trades.
7. Registration cases use the actual binding widgets and full physical UID, but
   only a RAM draft. Three/four distinct registrations open a persistent receipt.
   No review/save-to-NVS is allowed. A completed four-card RAM registry can be
   used by later demo cases; exiting TEST restores the saved identities. If no
   full fixed registry exists, run temporary Register 4 first.

Individual sound tests send the existing cue and wait for WROOM DONE before
freezing the receipt, or show unconfirmed feedback after 15 seconds. DONE means
the playback routine returned, not that a microphone heard sound. Game-action
receipts freeze immediately after the final required action and honestly show any
still-unconfirmed audio at that moment. Later feedback cannot change the receipt.
A missing TEST session acknowledgment ends after 15 seconds; a ten-minute limit
ends unfinished scenarios. Neither timeout dismisses a result. No DAC reset or
clip truncation is used. Robber remains individually selectable.

## What is and is not verified

- **Software verified:** host ASan/UBSan rules, registry, storage, checkpoint,
  NFC filter and protocol regressions; all 86 menu fixtures pass production
  `validState`; positive/negative outcomes and piece-limit isolation; real LVGL
  purchase, trade, development-card, production, seven, setup, rejection and
  approval callbacks; entering/completing/aborting/re-entering/back-to-back cases;
  intermediate/net-zero transfers, frozen receipts after 61 seconds of simulated
  LVGL time, late NFC/audio/save/load messages, fixed CLOSE, consecutive-scenario
  isolation, early dice-timer cancellation, stale sessions, category/scroll return,
  no demo SD/NVS writes, restored original game/RNG/cards and normal START GAME.
- **Build verified:** ESP-IDF v6.1 S3 for the receipt update; WROOM is unchanged. Screen captures are desktop
  LVGL renders, not photographs of the updated hardware.
- **Earlier firmware physical checks confirmed by the presenter:** category navigation, audible
  sound playback, registration of four physical cards, timeout result rendering,
  and automatic return to the TEST menu after sound/registration completion.
- **Receipt update physical spot check (December 3, 2026):** the presenter flashed
  the S3 update successfully (2,012,016 bytes, hash verified), restored the PCB
  connection and reported normal testing with no issues found. Individual cases
  were not enumerated, so this does not certify all scenarios or timing thresholds.
  The walkthrough below remains the reproducible checklist for teammates.
  Broader pending checks include remaining action/approval gates, removal
  boundary, acoustic timing, reader outage and restart recovery. Mocked UART
  tests do not certify those measurements or the full set of TIDRs.
- **Preserved product limitations:** no manual-transfer action (5.1); SCAN and
  TRADE share `ka_ching.raw` (6.1); development effects use the digital inventory,
  not recognition of physical development cards. Inactive-to-inactive trade is
  not expressible: the production API always uses the active player as initiator.
  These entries explain the boundary and execute no invented transaction.
- **Recovery diagnostic:** decode a real checkpoint into isolated RAM and replay
  the identical `SAVE:OK:<hash>` twice through the production acknowledgment
  handler. Show unchanged engine state. This does not simulate an SD power cycle;
  host regressions additionally cover acknowledgments after normal Resume.
- **Sound replay:** uses the exact normal `SOUND:<session>:<sequence>:<cue>` string
  and production replay guard. Display dispatch count/DUP feedback. A disabled
  button alone is not treated as proof. Double-tap purchase regression sends two
  CONFIRM events and verifies one committed purchase, one payment and one deck
  decrement. The frozen receipt does not claim to count later suppressed taps.
- **Approval expiry:** the test waits the real 60 seconds. The demo keeps its
  view open so the expiry can be seen; the full game's 30-second privacy lock is
  unchanged. The injected OFFLINE variant is labeled SIMULATED and restores the
  observed hardware-status text; the real variant waits for a real OFFLINE event.
- The old portable `checkoff.hpp` probes remain **host-only regression tests**.
  Their scoped assertions are not used to award passes on the device.

The owner's final PDP is authoritative. The teammate's newer request explicitly
includes 4.3, so this revision includes recognition timing even though it was not
part of the earlier checklist. S3 remains the rules/UI processor; WROOM remains
NFC/audio/SD/BLE. No architectural migration is implied by the PDP narrative.

## Requirement coverage

All paths below start at Welcome → TEST. Every finished result remains open until CLOSE returns to the
selected category. “SW” means automated
software checks. The physical spot checks are listed above; the table does not
claim complete hardware certification of any requirement.

| ID | Category / cases | Prepared state and presenter action | Actual evidence / exact endpoint | Status / limits |
| --- | --- | --- | --- | --- |
| 1.1 | Trading & Purchases / purchases, player/bank trades | Consistent bank and player inventories; personally confirm transaction | Before/after accounts, bank, totals=19 and nonnegative; transaction committed | SW; attached to real transactions |
| 1.2 | Trading & Purchases / Trade and four negative entries | P1 2 brick, P2 1 ore; propose/approve, request too much, leave empty, offer overlapping type | Accepted exchange after P2 APPROVE; negative request reaches rejection and transfers nothing | SW; inactive-to-inactive is an explicit API-boundary diagnostic |
| 1.3 | Trading & Purchases / Bank4, owned 3:1/2:1, unowned/wrong harbor, shortages | Correct port ownership and exact/insufficient funds; open Bank & Harbors and confirm | Correct real rate, changed bank/hands or rejection at final CONFIRM | SW |
| 1.4 | Trading & Purchases or Building & Setup / Road, Settlement, City; Buy Development Card | Exact cost and legal target/deck; select and confirm yourself | Actual new piece or private new card; payment and deck; no subsequent card play | SW |
| 1.5 | Trading & Purchases / Cancel and Reject | Affordable or one-ore-short card purchase; cancel/confirm | Cancellation or real error with unchanged inventory/deck | SW |
| 1.6 | Trading & Purchases / Double-tap, Recovery; Sound Effects / same notification | One affordable purchase; double-tap real CONFIRM; independently replay original acknowledgment/notification identity | Actual input count vs one deck decrement/payment; real ACK unchanged-state diagnostic; real sound DUP | SW; physical restart pending |
| 1.7 | Trading & Purchases / four effects, second card | Eligible owned card removed from deck; play through normal card screen | Knight ends after robber/theft; Monopoly/Plenty after effect; Road Building after both placements; second card after rejection | SW; not physical development-card identification |
| 2.1 | Dice & Robber / Normal roll, Second roll | Real production RNG, then already-rolled state | Normal dice animation settles; disabled roll plus explicit validator rejection | SW; no fairness proof from a few samples |
| 2.2 | Dice & Robber / Production, Seven | Forced next 2+3, H1 settlement/city; matching H16 blocked; nonmatching and Desert adjacency | Presenter rolls, actual balances after animation; measured synchronous rule time vs 2 seconds | SW; forced pair labeled, physical timing separate |
| 2.3 | Dice & Robber / Sole/Multiple shortage | Bank has one lumber; one city or multiple claimants; independent Ore stock | After presenter rolls/animation: sole city gets one; multiple lumber claimants get zero; Ore still pays | SW |
| 2.4 | Dice & Robber / Seven, Wrong discard, Full Robber | Hands 7/8/9, next pair 3+4 | Both actual discards 4/4, P1 keeps seven; wrong amount rejected; Full entry waits through theft | SW |
| 2.5 | Dice & Robber / Move, current hex, empty hand, ineligible, no victim | Robber at H10; eligible P2 at H1 or documented empty/no adjacency cases | Actual different-hex move plus eligible theft; no-victim ends after move; separate validator rejections | SW |
| 3.1 | Building & Setup / road and occupied/disconnected/blocked diagnostics | Correct network or one offending target; exact cost | Real new selected edge or unchanged ownership after validator rejection | SW |
| 3.2 | Building & Setup / settlement, occupied/adjacent/disconnected, First setup | Own road or offending location; setup exception | Real selected vertex placement or rejection; setup needs no prior road | SW |
| 3.3 | Building & Setup / City, empty/opponent/existing city diagnostics | Own settlement plus 2 grain/3 ore or one invalid target | Actual city and returned settlement supply, or unchanged rejected state | SW |
| 3.4 | Building & Setup / Last and Extra Road/Settlement/City | 14/4/3 pieces vs 15/5/4; enough funds, otherwise eligible target | Last allowed piece placed normally; extra submitted to validator and rejected | SW; removing one piece makes same extra target legal in fixture tests |
| 3.5 | Building & Setup / Full setup, P3 reversal | Fresh 3-player setup or P1/P2 first pairs already placed | Presenter places free pairs; endpoint Handoff at step6 or after P3's two pairs at step4 | SW; normal adjacent-road selector |
| 3.6 | Building & Setup / First vs Second settlement | Before P1 first or P3 second settlement | Endpoint immediately after settlement, before road; actual grant from non-Desert adjacent hexes | SW; Desert-adjacent legal site verified |
| 3.7 | Building & Setup / explicit illegal placement diagnostics | State snapshot before target submission | Real validator error; ownership, structure, piece/balance comparison | SW; UI omission is distinguished from engine rejection |
| 4.1 | NFC & Approvals / Register3/4, duplicate, unknown | RAM draft, P1 identity for duplicate, full fixed/temporary registry for unknown | 3/4 actual distinct UIDs; real duplicate/unknown rejection; no NVS write | SW with injected UART; HW needed |
| 4.2 | NFC & Approvals / Hold, Re-present, 299/300 | Card initially removed; real reader or separate synthetic timestamp filter | Five-second window with raw/emitted/suppressed counts; second same UID after re-presentation; explicit synthetic boundary output | SW; TA observes continuous hold/removal |
| 4.3 | NFC & Approvals / Recognition timing | Registered physical card | Recognized full UID/player and reader-transaction duration; endpoint at identification | SW handling; 2-second physical presentation requires external measurement |
| 5.1 | NFC & Approvals / Trade, Missing partner, Bank, Purchase, Manual transfer | Independent affordable fixtures | Both trade approvals/initiator confirmation before commit; missing partner observed 10 seconds without transfer | SW; manual transfer unavailable |
| 5.2 | NFC & Approvals / Cancel, Edit, Reader failure, Injected OFFLINE, 60s | Real pending approval | Cancel; cancel+edit+inspect cleared callback; real/injected offline clears callback; actual 60s expiry | SW; real outage pending |
| 6.1 | Sound Effects / six previews + gameplay entries | Production cue mapping; manually tap PLAY or real game action | Dispatch/DONE observed and clip allowed to settle; physical speaker must be heard | SW routing; SCAN/TRADE asset distinction remains missing |
| 6.2 | Sound Effects / replay + gameplay | Original production SOUND identity | Presenter triggers clip and resends same notification; show one dispatch and DUP, then return | SW; audible <=1-second onset needs microphone/trace |

## 45-minute presenter route

This route samples the independently accessible variants efficiently; do not claim
it replaces every repeated physical timing trial specified by the PDP.

| Time | Presenter actions |
| --- | --- |
| 0–3 min | Explain processor split, full-game preservation, TEST categories and controls; confirm real card/speaker readiness |
| 3–8 min | Buy Development Card; Upgrade to City; Road; show payment/conservation, private draw, piece/supply and real build cue |
| 8–14 min | Two-party trade with wrong-card retry; empty/insufficient trade; 4:1, 3:1, 2:1; one unowned/wrong harbor case |
| 14–19 min | Knight, Monopoly, Plenty and two personally chosen free roads; second-card rejection |
| 19–27 min | Normal roll; Full Robber Sequence with 7/8/9 cards; production, sole/multiple shortages; wrong discard/current-hex diagnostic |
| 27–33 min | Short P3 setup reversal; second/first settlement resources; final-piece/extra-piece and one blocked/disconnected placement |
| 33–39 min | Register3/4, duplicate and fifth unknown card; physical hold/re-present, 299/300 simulated boundary, recognition latency |
| 39–43 min | Missing partner; cancel/edit; real 60s expiry while explaining invalidation; preview/replay actual sound notifications |
| 43–45 min | Record known capability/timing gaps; exit TEST; show normal START GAME / RESUME still present |

For complete coverage, each additional negative case remains independently
selectable without preceding gameplay. Keep separate evidence for repetitions,
power-cycle recovery, acoustic timing and the physical failure case.

## Physical timing and audio evidence

- Keep one card stationary for the five-second hold. Counters are deltas since the
  first stats poll, and accepted events are counted within the scenario. Missed
  reads are displayed; these counters alone do not prove continuous physical hold.
  Remove/re-present separately; the real WROOM debounce helper requires >=300 ms
  without detection. The 299/300 entries feed synthetic timestamps to that same
  helper in isolated RAM and inject no physical UID.
- Recognition shows PN532 scan-command duration on WROOM. This is neither UART
  round-trip nor the start of physical presentation. For PDP 4.3, record a card
  crossing the marked reader position and the recognized-player display with a
  shared-timestamp camera/logic capture; repeat per card as required. Compare
  physical presentation-to-identification with two seconds. Do not synchronize
  separate MCU clocks by subtracting their absolute timestamps.
- For 6.2, record the initiating touch or relevant UART event and a microphone
  waveform on one time base. Compare to the first audible onset, <=1 second.
  Replay the identical event and show no second waveform/dispatch. WROOM DONE
  means DAC write returned; neither DONE nor DISPATCH proves acoustic output.
- Existing mapping: DICE → `dice_louder.raw`, ROBBER → `robber.raw`, ERROR →
  `error.raw`, BUILD → `build.raw`, TRADE and SCAN → `ka_ching.raw`.
  These assets, DAC GPIO25, normal playback code and volume are unchanged.
- Use a lab-approved reader isolation method for actual OFFLINE testing. Do not
  short powered pins to create an error. If no safe isolated-reader failure method
  is available, use the explicitly injected diagnostic and record the physical
  case as unverified. Hardware restart recovery requires an expendable normal game
  and backed-up checkpoint outside RAM-only TEST.

## Isolation and changes

`originalGame` holds the complete live engine while a separate fixture is active.
Exit restores that exact engine/RNG plus card identities, draft/UI and save flags.
Normal autosave calls are guarded; test-mode SAVE/LOAD/BOARD replies are consumed.
Registration review/save buttons cannot write NVS. Tests assert no BEGIN/DATA/END
or LOAD requests and zero registry writes. A canceled real dice-animation timer
is explicitly deleted before another fixture is installed.

Each scenario opens a distinct `TEST:OPEN:<session>` envelope, acknowledged by
`TEST:READY:<session>`, maintained by PING and closed on return/abort. WROOM tags
UID and audio telemetry with the scenario identity. S3 ignores untagged/stale UID
while testing. An NFC scan crossing OPEN/CLOSE does not consume the debounce entry;
the next ordinary scan can identify the card. Driver, poll cadence, pinout and
filter thresholds remain unchanged. Outside TEST the envelope is inactive.

Gameplay/previews send the normal SOUND command; WROOM retains the production
sequence replay guard, attaching optional DISPATCH/DONE/DUP/QUEUE_FULL telemetry.
Raw counters use `TEST:STATS` / `TEST:NFC`; scan timing uses `TEST:UID`. Sessions
expire after 30 seconds without activity; S3 pings every 10 seconds. Early close
invalidates queued old test sounds, while an in-progress clip finishes. Up to 128
sound observations are retained per scenario, bounding demo RAM use.

| File | Firmware / purpose |
| --- | --- |
| `main/main.c`, `main/uart_ui_dispatch.h` | S3: forward TEST messages through the physical UART receive allowlist; share that boundary with host UI tests |
| `main/catan_ui.cpp` | S3: guarded TEST entry, production-action observation, no-save boundary, dice timer/forced-roll hook, temporary card safeguards |
| `main/demo_receipt.hpp`, `main/demo_receipt_ui.inc` | S3 + host: committed transfer ledger, frozen evidence, TEST-only holdings/shortage previews |
| `tests/demo_receipt.cpp` | Host: net-zero intermediate transfers and observer/rules equivalence |
| `main/demo_scenarios.hpp` | S3 + host: menu catalog and validated starting fixtures; no alternate rule engine |
| `main/checkoff_ui.inc` | S3: playable navigation, session isolation, endpoint observation, frozen receipt and explicit CLOSE |
| `wroom_firmware/main/main.c` | WROOM: optional session-tagged telemetry, audio envelope/replay reporting, stale demo queue/read handling |
| `wroom_firmware/main/checkoff_audio.h` | WROOM + host: bounded diagnostic-session parser/expiry, retained from initial checklist work |
| `tests/game_ui.cpp` | Host: real LVGL callbacks and production UART allowlist with fake UART/NVS, playable acceptance and isolation plus normal-game regression |
| `tests/demo_fixtures.cpp` | Host: all fixtures valid, real rule results, independent shortage and piece-limit checks |
| `main/checkoff.hpp`, `tests/checkoff.cpp`, `tests/checkoff_audio.c` | Host probes/session regressions retained from the earlier additive work; not a device PASS UI |
| `tools/test-board-integration.sh` | Runs original suites plus additive fixture/session probes |
| `README.md`, `docs/CHECKOFF_TEST_MODE.md` | Entry instructions, complete coverage, limitations, verification and reproduction |

No edits to `catan_game.hpp`, checkpoint/registry implementation, PN532 driver or
filter, UART driver/pins, DAC implementation/assets, SD/board storage, BLE or iOS
App sources. Normal UI hooks are guarded by TEST state; normal regression tests
remain in the test executable.

## Build, identify ports and flash

Clone the `main` branch of either repository and run these commands from its root.
Activate your installed ESP-IDF v6.1 environment first (`source /path/to/esp-idf/export.sh`).
Build before running the tests so the pinned managed dependencies are available:

```sh
bash tools/build-release.sh
bash tools/test-board-integration.sh
bash tools/test-game-ui.sh
python -m serial.tools.list_ports -v
```

The build script uses checked-in configurations for both targets.
Firmware outputs are `build/release-s3/lvgl_v9_5_0_porting.bin` and
`wroom_firmware/build/release-wroom/wroom_firmware.bin`.

Identify USB adapters, not just enumeration order: the display UART adapter was
CH343, VID:PID `1A86:55D3`, serial `5B90170385`, previously
`/dev/cu.usbmodem5B901703851`; WROOM was CP2102, VID:PID `10C4:EA60`, previously
`/dev/cu.usbserial-0001`. Those are historical examples, not current port detection.
Confirm with `list_ports -v` (or disconnect/reconnect one adapter and compare).

When explicitly ready to flash, substitute the verified device paths:

```sh
idf.py -B build/release-s3 -p S3_PORT -b 115200 flash
(cd wroom_firmware && idf.py -B build/release-wroom -p WROOM_PORT -b 115200 flash)
```

S3: UART1, USB in the UART-labeled Type-C connector. If manual download mode is
needed, hold BOOT, press/release RESET, then release BOOT after about three seconds.
After flashing, BOOT must be released; reset and confirm Catan. Return to UART2
with the inter-board cable connected for the live demo. WROOM uses its own USB
adapter. Do not erase flash/NVS or format the SD. The build/host scripts do not
open ports or flash anything. Use the root README for established wiring/power.

For framebuffer inspection:

```sh
mkdir -p /tmp/catan-playable-captures
CATAN_UI_CAPTURE_DIR=/tmp/catan-playable-captures bash tools/test-game-ui.sh
```

PPM captures are 800×480 renders. S3 application logs use its configured native USB
Serial/JTAG console; do not assume the UART-labeled flashing port carries printf.
GPIO43/44 remain the inter-board UART.

## Complete independent scenario catalog

Prepared inventories below use **Brick/Lumber/Wool/Grain/Ore**. R/S/C gives the
road/settlement/city counts for P1, P2, P3. The full topology is in the fixture
factory and is checked with the production state validator. Every row is software
verified as a valid starting fixture; normal interactive endpoint families also
run through LVGL regression. Physical verification is limited to the spot checks above.


### Trading & Purchases

| Entry / IDs | Prepared state | Presenter action | Exact endpoint |
| --- | --- | --- | --- |
| Player trade: 2 brick for 1 ore [1.1 1.2 5.1] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Scan P1; propose 2 Brick for P2's 1 Ore, then both players approve. | P2 APPROVE TRADE commits the exchange. |
| Trade: insufficient holdings [1.2 1.5] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Request 2 Ore from P2 (who has 1), then complete both approvals. | Real rejection after the advertised attempted action; no further successful action required. |
| Trade: empty offer [1.2 1.5] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open Player Trade and press Review with an empty offer. | Real rejection after the advertised attempted action; no further successful action required. |
| Trade: same resource both sides [1.2 1.5] | P1 2/0/0/0/0; P2 1/0/0/0/0; P3 0/0/0/0/0; bank 16/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Offer 1 Brick for 1 Brick, then complete both approvals. | Real rejection after the advertised attempted action; no further successful action required. |
| Inactive players: API boundary diagnostic [1.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Inspect why this UI/API cannot request a trade excluding the active player. | Presenter opens boundary diagnostic; limitation displayed, no fabricated action. |
| Bank exchange 4:1 [1.1 1.3 5.1] | P1 4/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 15/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Scan P1; open Bank & Harbors and confirm 4 Brick for 1 Lumber. | Final CONFIRM changes actual bank/player balances. |
| Owned generic harbor 3:1 [1.3] | P1 3/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 16/19/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Scan P1; confirm 3 Brick for 1 Lumber at the owned generic harbor. | Final CONFIRM changes actual bank/player balances. |
| Owned brick harbor 2:1 [1.3] | P1 2/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 17/19/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Scan P1; confirm 2 Brick for 1 Lumber at the owned brick harbor. | Final CONFIRM changes actual bank/player balances. |
| Opponent's harbor: no discount [1.3 1.5] | P1 2/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 17/19/19/19/19; R/S/C 0/0/0, 0/1/0, 0/0/0 | Inspect the real 4:1 rate, then try exchanging with only 2 Brick. | Real rejection after the advertised attempted action; no further successful action required. |
| Wrong resource at specialized harbor [1.3 1.5] | P1 2/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 17/19/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | The harbor is for Ore; inspect 4:1 and try paying only 2 Brick. | Real rejection after the advertised attempted action; no further successful action required. |
| Bank trade: player shortage [1.3 1.5] | P1 3/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 16/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Confirm a 4:1 exchange while P1 holds only 3 Brick. | Real rejection after the advertised attempted action; no further successful action required. |
| Bank trade: bank shortage [1.3 1.5] | P1 4/0/0/0/0; P2 0/19/0/0/0; P3 0/0/0/0/0; bank 15/0/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Confirm Brick for Lumber when all 19 Lumber are held by P2. | Real rejection after the advertised attempted action; no further successful action required. |
| Buy Road [1.1 1.4 3.1 6.1] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Scan P1; Build & Expand > Road; choose a legal edge and confirm. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Buy Settlement [1.1 1.4 3.2 6.1] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 1/0/0, 0/0/0, 0/0/0 | Scan P1; Build & Expand > Settlement; select a legal vertex and confirm. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Upgrade to City [1.1 1.4 3.3 6.1] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/1/0, 0/0/0, 0/0/0 | Scan P1; Build & Expand > City; select your settlement and confirm. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Buy Development Card [1.1 1.4 6.1] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Scan P1; Build & Expand > Development; confirm and see your actual new card. | One real deck decrement and fresh card acquired; no subsequent card play. |
| Cancel an affordable purchase [1.5 5.2] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open the development-card purchase confirmation, then press Cancel. | CANCEL on the real purchase confirmation, with no payment/item. |
| Reject an unaffordable purchase [1.4 1.5] | P1 0/0/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Try buying a development card while one Ore short; press Confirm. | Real rejection after the advertised attempted action; no further successful action required. |
| Double-tap one card purchase [1.6] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Buy one development card; double-tap Confirm and observe inputs versus charges. | One real deck decrement and fresh card acquired; no subsequent card play. |
| Recovery replay: protocol boundary [1.6] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Inspect the real save-ack identity and the limits of a RAM-only demonstration. | Presenter replays original SAVE acknowledgment identity twice through production handler; actual unchanged engine state displayed, no SD writes. |
| Play Knight + robber + theft [1.7 2.5] | P1 0/0/0/0/0; P2 0/0/0/0/3; P3 0/0/0/0/2; bank 19/19/19/19/14; R/S/C 0/1/0, 0/1/0, 0/0/0 | Play the owned Knight, move to H1, then steal from P2. | Knight has been played, robber moved and eligible theft resolved to Actions. |
| Play Monopoly [1.1 1.7] | P1 0/0/0/0/0; P2 0/0/0/0/3; P3 0/0/0/0/2; bank 19/19/19/19/14; R/S/C 0/1/0, 0/1/0, 0/0/0 | Open Your Cards, choose Monopoly and a resource, then confirm. | Owned card played and actual resource effect applied. |
| Play Year of Plenty [1.1 1.7] | P1 0/0/0/0/0; P2 0/0/0/0/3; P3 0/0/0/0/2; bank 19/19/19/19/14; R/S/C 0/1/0, 0/1/0, 0/0/0 | Open Your Cards, select two resources for Year of Plenty, then confirm. | Owned card played and actual resource effect applied. |
| Play Road Building [1.7 3.1] | P1 0/0/0/0/0; P2 0/0/0/0/3; P3 0/0/0/0/2; bank 19/19/19/19/14; R/S/C 0/1/0, 0/1/0, 0/0/0 | Play Road Building, then personally place and confirm both free roads. | Both personally selected free placements resolved; phase returns to Actions. |
| Try a second action card [1.7] | P1 0/0/0/0/0; P2 0/0/0/0/3; P3 0/0/0/0/2; bank 19/19/19/19/14; R/S/C 0/1/0, 0/1/0, 0/0/0 | One card was already played this turn; try playing the owned Knight. | Real rejection after the advertised attempted action; no further successful action required. |

### Dice & Robber

| Entry / IDs | Prepared state | Presenter action | Exact endpoint |
| --- | --- | --- | --- |
| Normal random dice roll [2.1 6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Scan P1 and press the normal Roll Dice button; watch both dice settle. | Real animation finishes after the accepted roll and actual distribution. |
| Second roll: UI + validator diagnostic [2.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Inspect disabled Roll Dice, then use Try second roll to reach the real validator. | TRY SECOND ROLL calls real roll validator; rejection shown. |
| Settlement + city production (forced 2+3) [2.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/1/0, 0/0/1, 0/2/0; next 2+3 | Press Roll Dice: H1 pays 1/2; matching H16 is robber-blocked; Desert pays none. | Real animation finishes after the accepted roll and actual distribution. |
| Sole claimant shortage (forced 2+3) [2.3] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/18/0/0/0; bank 19/1/19/19/19; R/S/C 0/0/1, 0/0/0, 0/2/0; next 2+3 | Press Roll Dice; a city claims 2 Lumber but the bank has only 1. | Real animation finishes after the accepted roll and actual distribution. |
| Multiple claimant shortage (forced 2+3) [2.3] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/18/0/0/0; bank 19/1/19/19/19; R/S/C 0/1/0, 0/0/1, 0/2/0; next 2+3 | Press Roll Dice; scarce Lumber pays nobody, while Ore pays independently. | Real animation finishes after the accepted roll and actual distribution. |
| Seven: discards, move and steal (forced 3+4) [2.4] | P1 7/0/0/0/0; P2 0/8/0/0/0; P3 0/0/9/0/0; bank 12/11/10/19/19; R/S/C 0/0/0, 0/1/0, 0/0/0; next 3+4 | Roll; P2/P3 discard four each, then move and complete any theft. | Both discards, robber movement and any eligible theft resolved; phase reaches Actions. |
| Full Robber Sequence (forced 3+4) [2.4 2.5 6.1] | P1 7/0/0/0/0; P2 0/8/0/0/0; P3 0/0/9/0/0; bank 12/11/10/19/19; R/S/C 0/0/0, 0/1/0, 0/0/0; next 3+4 | Roll; complete both discards, move the robber to H1, then steal from P2. | Both discards, robber move and eligible theft resolved; phase reaches Actions. |
| Incorrect discard amount [2.4 1.5] | P1 7/0/0/0/0; P2 0/8/0/0/0; P3 0/0/9/0/0; bank 12/11/10/19/19; R/S/C 0/0/0, 0/1/0, 0/0/0 | At P2's discard page select fewer than 4, then confirm the rejection. | Real rejection after the advertised attempted action; no further successful action required. |
| Move robber and steal [2.5] | P1 0/0/0/0/0; P2 1/2/0/0/3; P3 0/0/0/0/0; bank 18/17/19/19/16; R/S/C 0/0/0, 0/1/0, 0/0/0 | Scan P1; move the robber to H1 and select P2 for the theft. | Accepted move and eligible theft resolved to Actions. |
| Current robber hex: validator diagnostic [2.5] | P1 0/0/0/0/0; P2 1/2/0/0/3; P3 0/0/0/0/0; bank 18/17/19/19/16; R/S/C 0/0/0, 0/1/0, 0/0/0 | Inspect excluded current H10, then explicitly submit it to the real validator. | Explicit invalid-target diagnostic reaches the real validator; rejection shown. |
| Robber beside empty hand [2.5] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/1/0, 0/0/0 | Move the robber to H1; P2 is adjacent but has no resources to steal. | Accepted move resolves immediately because no eligible victim exists. |
| Ineligible victim: validator diagnostic [2.5] | P1 0/0/0/0/0; P2 1/2/0/0/3; P3 0/0/0/0/0; bank 18/17/19/19/16; R/S/C 0/0/0, 0/1/0, 0/0/0 | Inspect eligible P2, then explicitly submit nonadjacent P3 to the validator. | Explicit invalid-target diagnostic reaches the real validator; rejection shown. |
| Robber with no eligible victim [2.5] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Choose a different hex and confirm; no opponents own buildings on this board. | Accepted move resolves immediately because no eligible victim exists. |

### Building & Setup

| Entry / IDs | Prepared state | Presenter action | Exact endpoint |
| --- | --- | --- | --- |
| Connected road [3.1 1.4] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Build a road using the normal legal-edge selector and Confirm. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Occupied edge: validator diagnostic [3.1 3.7] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 1/1/0, 0/0/0, 0/0/0 | Inspect legal choices, then submit the highlighted occupied edge via the diagnostic. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Disconnected road: validator diagnostic [3.1 3.7] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Inspect legal choices, then submit the disconnected edge via the diagnostic. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Opponent blocks road: validator diagnostic [3.1 3.7] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 1/0/0, 0/1/0, 0/0/0 | Submit an extension through P2's settlement to the real road validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Legal connected settlement [3.2 1.4] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 1/0/0, 0/0/0, 0/0/0 | Build a settlement on an empty, distant vertex linked to your road. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Occupied vertex: validator diagnostic [3.2 3.7] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Submit the occupied vertex to the real settlement validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Adjacent building: validator diagnostic [3.2 3.7] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 1/1/0, 0/0/0, 0/0/0 | Submit the vertex next to an existing building to the real validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| No own road: validator diagnostic [3.2 3.7] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 0/1/0, 0/0/0, 0/0/0 | Submit an empty distant vertex without your own road outside setup. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Upgrade to City / return settlement [3.3 1.4] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/1/0, 0/0/0, 0/0/0 | Build a City on your settlement; observe the board and returned settlement piece. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| City on empty site: diagnostic [3.3 3.7] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/0/0, 0/0/0, 0/0/0 | Submit an empty vertex to the production city-upgrade validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| City on opponent site: diagnostic [3.3 3.7] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/0/0, 0/1/0, 0/0/0 | Submit P2's settlement to the production city-upgrade validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| City on existing city: diagnostic [3.3 3.7] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/0/1, 0/0/0, 0/0/0 | Submit an existing city to the production upgrade validator. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Place road number 15 [3.4] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 14/1/0, 0/0/0, 0/0/0 | Choose and confirm the last allowed road using the real placement page. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Attempt road number 16: diagnostic [3.4 3.7] | P1 1/1/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/19/19/19; R/S/C 15/1/0, 0/0/0, 0/0/0 | Inspect the empty legal-site list; submit one extra connected road via the diagnostic. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Place settlement number 5 [3.4] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 1/4/0, 0/0/0, 0/0/0 | Select and confirm the fifth settlement at an eligible connected location. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Attempt settlement number 6: diagnostic [3.4 3.7] | P1 1/1/1/1/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 18/18/18/18/19; R/S/C 1/5/0, 0/0/0, 0/0/0 | Submit an empty distant connected site with all five settlements in use. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Place city number 4 [3.4] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/1/3, 0/0/0, 0/0/0 | Select an owned settlement and confirm the fourth city upgrade. | Selected piece is placed/upgraded by final CONFIRM; actual board and payment displayed. |
| Attempt city number 5: diagnostic [3.4 3.7] | P1 0/0/0/2/3; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/17/16; R/S/C 0/1/4, 0/0/0, 0/0/0 | Submit an owned settlement when all four city pieces are already in use. | SUBMIT EXCLUDED SITE invokes real build validator; actual error and unchanged state shown. |
| Full 3-player snake setup [3.2 3.5 3.6] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Choose each settlement and its adjacent road: P1, P2, P3, P3, P2, P1. | All six free pairs placed; setup reaches Handoff (no later turn needed). |
| Short setup: P3 then P3 reversal [3.5] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 1/1/0, 1/1/0, 0/0/0 | P1/P2 first pairs are prepared; place P3's first and second pairs yourself. | P3 first and second pairs placed; setupStep reaches 4. |
| Second settlement resources / Desert [3.6] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 1/1/0, 1/1/0, 1/1/0 | Place P3's second settlement; choose a legal site beside H10 Desert for comparison. | Selected settlement placed; phase becomes SetupRoad, before road placement. |
| First settlement: no resource grant [3.2 3.6] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Choose a first settlement without a road; observe zero resource grant. | Selected settlement placed; phase becomes SetupRoad, before road placement. |

### NFC & Approvals

| Entry / IDs | Prepared state | Presenter action | Exact endpoint |
| --- | --- | --- | --- |
| Register 3 cards temporarily [4.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Tap each player slot and scan three distinct physical cards; nothing is saved. | Three/four distinct real UIDs in RAM draft; no persistent save. |
| Register 4 cards temporarily [4.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Tap each player slot and scan four distinct physical cards; nothing is saved. | Three/four distinct real UIDs in RAM draft; no persistent save. |
| Reject duplicate registration [4.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | P1's real card is prepared in RAM; tap Player 2 and scan P1's card. | Actual duplicate assignment refused, unchanged RAM draft. |
| Reject unregistered card [4.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | At Player 1's access page, present a fifth unregistered physical card. | Actual fifth/unbound UID rejected at P1 gate. |
| Hold card for 5 seconds [4.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Place one card and hold it still for 5 seconds; watch raw reads versus accepted IDs. | Five seconds after first accepted UID; show real counters, TA evaluates continuity. |
| Remove and present the same card [4.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Scan once, remove for at least 300 ms, then present the same card again. | Second accepted UID; show whether it equals the first, not an invented pass. |
| 299 ms removal: simulated diagnostic [4.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Inject 299 ms to exercise the real filter with synthetic timestamps. | Presenter injects labeled synthetic timestamps into the existing filter; returned acceptance value displayed. |
| 300 ms removal: simulated diagnostic [4.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Inject 300 ms to exercise the real filter with synthetic timestamps. | Presenter injects labeled synthetic timestamps into the existing filter; returned acceptance value displayed. |
| Recognition timing observation [4.3] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Present P1's real card; compare measured firmware stages with external timing. | A registered full UID recognized; measured reader-transaction time displayed. |
| Both-player approval / wrong-card retry [5.1 1.2] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Propose the trade, try a wrong card at a gate, then complete both approvals. | P2 APPROVE TRADE commits the exchange. |
| Withhold partner approval [5.1] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Approve as P1; withhold P2's card/approval for 10 seconds and observe no charge. | Ten seconds after P1 approval with P2 approval still absent; unchanged state shown. |
| Initiator approval: bank trade [5.1] | P1 4/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 15/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Identify P1 and explicitly confirm a 4:1 bank exchange. | Final CONFIRM changes actual bank/player balances. |
| Initiator approval: purchase [5.1] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Identify P1 and explicitly confirm a development-card purchase. | One real deck decrement and fresh card acquired; no subsequent card play. |
| Manual transfer: unavailable [5.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Inspect the limitation: the normal product has no manual-transfer action. | Presenter opens boundary diagnostic; limitation displayed, no fabricated action. |
| Cancel, edit, inspect old approval [5.2] | P1 2/0/0/0/0; P2 0/0/0/0/1; P3 0/0/0/0/0; bank 17/19/19/19/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open a trade confirmation, Cancel, change quantities, then inspect the cleared approval. | After Cancel and a quantity edit, presenter inspects cleared callback/approval state. |
| Cancel pending approval [5.2 1.5] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open an affordable purchase confirmation and Cancel without paying. | CANCEL on the real purchase confirmation, with no payment/item. |
| Actual reader failure during approval [5.2] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open purchase confirmation; induce a real reader outage using the lab procedure. | Real/injected NFC OFFLINE clears the pending normal approval. |
| Injected reader-OFFLINE diagnostic [5.2] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open purchase confirmation, then press Inject OFFLINE (does not power-cycle hardware). | Real/injected NFC OFFLINE clears the pending normal approval. |
| Real 60-second approval expiry [5.2] | P1 0/0/1/1/1; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/18/18/18; R/S/C 0/0/0, 0/0/0, 0/0/0 | Open purchase confirmation and leave it unconfirmed for 60 seconds. | Real 60-second elapsed approval timer clears the pending action. |

### Sound Effects

| Entry / IDs | Prepared state | Presenter action | Exact endpoint |
| --- | --- | --- | --- |
| Hear a Sound: Dice Roll [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play Dice Roll to hear the existing production clip. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Hear a Sound: Robber [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play Robber to hear the existing production clip. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Hear a Sound: Error [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play Error to hear the existing production clip. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Hear a Sound: Build [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play Build to hear the existing shared building clip. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Hear a Sound: Successful Transaction [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play Transaction to hear the existing production clip. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Hear a Sound: NFC Scan [6.1] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Press Play NFC Scan; this uses the same asset as Transaction in the current product. | Presenter presses PLAY; actual SOUND command observed, then actual DONE or feedback timeout opens a receipt that stays until CLOSE. |
| Real sound event + same-notification replay [6.2] | P1 0/0/0/0/0; P2 0/0/0/0/0; P3 0/0/0/0/0; bank 19/19/19/19/19; R/S/C 0/0/0, 0/0/0, 0/0/0 | Play Dice once, then resend the identical SOUND notification and observe dispatch count. | Presenter sends identical SOUND notification; matching production DUP feedback and original completion observed. |

## Manual-CLOSE receipt update: build / on-device walkthrough

Only the **S3 screen firmware** needs reflashing for this update. From the repo root,
after activating ESP-IDF v6.1, use `idf.py -B build/release-s3 build`, then run the
host checks above. Identify the S3 serial port with `python -m serial.tools.list_ports -v`.
With the screen set to UART1, flash using
`idf.py -B build/release-s3 -p S3_PORT -b 115200 flash` (replace S3_PORT).
Retain the established wiring and return to UART2 for testing. No erase-flash,
NVS reset or WROOM reflash is needed.

1. TEST → Building & Setup → Upgrade to City. Scan Player 1, choose the settlement,
   then confirm. Verify 2 Grain and 3 Ore go to Bank, V changes to a city, and the
   city/settlement supplies change. Wait at least a minute and scan another card:
   the receipt must remain identical. Scroll, then CLOSE to the same category.
2. Trading & Purchases → Trade: insufficient holdings. Offer 2 Brick and request
   2 Ore: Player 2 holds 1, so the preview must show a shortage of 1 before approval.
   Complete both real approvals; the receipt must say rejected, no exchange, and
   unchanged balances. CLOSE and run a valid trade; the previous receipt must not leak.
3. Dice & Robber → Full Robber Sequence. Roll, discard four Lumber as P2 and four
   Wool as P3, move as P1 and select P2. Confirm three separate transfer entries,
   the robber destination and actual stolen resource; no receipt before the theft.
4. Sound Effects → Hear a Sound: Robber → PLAY ROBBER. Verify the requested cue,
   acknowledgment/timeout wording, audible speaker output, and manual CLOSE.

Desktop tests exercise real LVGL callbacks with mocked UART/NVS and simulated time.
They do not certify physical touch, UART delivery, power stability or audibility.

Files changed by the persistent-receipt update (repo-relative paths):

- `main/catan_game.hpp`: optional TEST observer on committed resource changes.
- `main/catan_ui.cpp`: frozen-result input/navigation guards and TEST rendering dispatch.
- `main/checkoff_ui.inc`: manual completion flow, frozen evidence and sound feedback handling.
- `main/demo_receipt.hpp`: ordered transfer ledger, reconciliation and action-state observations.
- `main/demo_receipt_ui.inc`: readable receipts and TEST trade/bank/confirmation previews.
- `main/demo_scenarios.hpp`: Seven instruction and endpoint aligned with the full robber sequence.
- `tests/game_ui.cpp`: persistent results, late events, repeated input, scrolling, CLOSE and normal-game regression.
- `tests/demo_receipt.cpp`: intermediate/net-zero transfers and optional-observer equivalence.
- `tools/test-board-integration.sh`: run the receipt ledger regression with the existing suites.
- `README.md`: updated TEST presentation behavior and verification scope.
- `docs/CHECKOFF_TEST_MODE.md`: presenter instructions, implementation scope and on-device walkthrough.
