# CATAN game rules, harbors, scores, and exit / resume

This update is limited to the S3 game engine and game UI. It does not change the
WROOM firmware, NFC reader/UID filtering, fixed-card NVS adapter, UART/BLE
protocol, SD driver, display initialization, or iPhone application.

Rules reference: [CATAN base-game Rules & Almanac](https://www.catan.com/sites/default/files/2021-06/catan_base_rules_2020_200707.pdf)
and [official base-game FAQ](https://www.catan.com/faq/catan). This is the 3–4 player
base game with a combined trade/build phase and a digital development-card deck.
Do not draw a second development card from the physical deck.

## Start a game and configure harbors

1. Choose a sample or load a phone board from an SD slot. Confirm the board.
2. On **Set physical harbors**, select a coastal edge. Its `E`, `H`, and endpoint
   `V` numbers identify the highlighted edge on the displayed map.
3. Choose **Generic 3:1** or the resource-specific **2:1** type and tap
   **APPLY TO EDGE**. **No harbor / remove** removes that edge's assignment.
4. A full base-game board has nine harbors: four generic plus one per resource.
   Only coast edges are accepted; two harbors cannot share a vertex. Remove an
   existing harbor before moving it or reusing its resource type.
5. Confirm all nine harbors. Alternatively, clear all and explicitly choose
   **CONTINUE WITHOUT HARBORS (4:1)** for a simplified game. Partial sets cannot
   start a game. Sample layouts start with editable demonstration harbors.
6. Add players with their existing fixed cards. Seat participating player numbers
   in clockwise numerical order; the highest roll starts, with tied highest rolls
   rerolled. New games place the robber on the desert: move the physical robber
   there too. The scanned preview can still show its original location.

Harbors are configured on S3, without modifying the phone JSON/BLE schema. They
are saved in the game checkpoint and restored by Resume. Reloading a phone board
clears its harbor assignments; re-enter them for that newly loaded board. A
settlement or city on either harbor endpoint grants the rate; multiple harbors
use the most favorable applicable rate.

## Scoring and game completion

- Settlement: 1 VP; city: 2 VP total (an upgrade replaces the settlement).
- Longest Road and Largest Army: 2 VP each.
- Victory Point development card: 1 VP, including cards bought this turn.
- The private home page shows your full score. **TABLE AWARDS** shows public
  scores only, keeping VP cards hidden until the game ends.
- Only the active player can win. Reaching 10 or more VP ends the game, including
  buying a VP card, gaining an award, or placing the first road of Road Building.
  A player with enough points outside their turn wins when their next turn is
  acknowledged, before rolling. The terminal page reveals final scores and
  rejects further rolls, builds, trades, and development-card actions.

Longest Road follows a continuous trail without using an edge twice. Branches
are not simply added together; loops can count, and an opponent's building stops
traversal at that vertex. Own buildings do not interrupt the road. At least five
segments are needed. The current holder keeps a tie. When that holder is no
longer tied for the maximum, a sole eligible leader receives the award; tied new
leaders leave it unassigned. Building or cutting roads recalculates the award.
Largest Army requires at least three played knights; a tie keeps the holder.

After rolling seven, players with more than seven resources discard half, rounded
down. Each discard uses that player's card. Before moving the robber, access is
returned to the active player's card, and the move requires confirmation. A
knight moves the robber without triggering discards. The robber must change
hexes; stealing selects one random resource from an eligible adjacent opponent
with resources. After a pre-roll knight, the player still must roll unless the
game has already ended in victory.

## Exit, save, and Resume

**EXIT** is available throughout the game. It opens an explicit confirmation:

- **CANCEL** keeps the current game. An interrupted trade/action approval is
  canceled and must be started again.
- **SAVE & EXIT** writes the current checkpoint and waits for the matching
  `SAVE:OK` acknowledgement before returning home. SD failure or an eight-second
  timeout keeps the game open, with retry/cancel options. A board must be loaded.
- **EXIT WITHOUT SAVING** sends no additional save and stops future save retries
  for this session. It does not erase or roll back earlier autosaves. An already
  transmitted autosave may still finish; Resume always uses the latest valid
  checkpoint on SD.

At the main menu, **RESUME SAVED GAME** restores the saved board, harbors, players,
resources, buildings, development deck, awards, turn/subphase, and completed-game
state. Private pages require the correct fixed NFC card again. Transaction-history
text is not part of the checkpoint. New gameplay after a fresh Start can replace
an earlier autosave; this remains a single resumable game, not a save-slot browser.

## Checkpoint compatibility and validation

New game checkpoints begin with `CATAN2`. The previous unversioned game format is
rejected with a clear message; start a new game after installing this update.
**Fixed NFC card bindings and the three phone-board JSON slots are separate and
are preserved.** No NVS erase or SD formatting is needed.

Restore parses a candidate first, checks the payload bound/version, player IDs,
UIDs, owners/indices, phases, inventories, conservation, board/token counts,
harbors, awards and winner, and only then replaces the current game. Malformed,
truncated, trailing, or incompatible data cannot partially alter the live state.
A fresh caller-supplied random generator is retained when restoring, rather than
restarting all resumed games with the same random seed.

## Reproduce checks

Resolve the project's pinned ESP-IDF managed components using the existing build
setup first. On a host with a C/C++17 compiler, CMake and Ninja:

```sh
bash tools/test-board-integration.sh
bash tools/test-game-ui.sh
```

The first script covers board JSON/storage/import, fixed identities and NVS
failure handling, NFC filtering/status, game rules and checkpoint validation.
AddressSanitizer/UndefinedBehaviorSanitizer are enabled on the relevant host tests.
The second builds the pinned LVGL and exercises production widgets/callbacks with
fake UART/NVS: harbor setup, the robber card gate, exit/cancel, save errors,
timeouts, successful acknowledgements, Resume, and a VP-card victory.
Both scripts use temporary output directories and never open hardware ports.

Build S3 with the project's existing ESP-IDF configuration/build directory. Do
not erase flash, change GPIO/PSRAM settings, or reflash WROOM for this game-only
update. The local validation used ESP-IDF v6.1 and `build/ble-json-s3`.

## Physical acceptance after installing the S3 update

1. Confirm all previously bound cards still identify the same players.
2. Load a phone board, enter physical harbors, and verify the proper bank rates.
3. Roll seven with another player discarding last; verify the active player's
   card is required before moving the robber.
4. Exercise road branches, ties, a cut by an opponent's settlement, and a VP-card
   win; compare the public/private scores and terminal screen.
5. Save and exit, then Resume; verify state and harbors. Repeat with SD unavailable:
   saving must stay on the exit page rather than claim success.
6. Recheck SD removal/reinsertion, NFC player access and phone BLE transfer.

Host/compile checks do not establish electrical stability or replace these
physical checks. No hardware flash is performed by either test script.
