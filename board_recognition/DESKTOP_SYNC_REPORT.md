# Desktop Python / iOS recognition synchronization

Date: 2026-11-22

The desktop Python/OpenCV implementation has been updated in place, retaining the original `catan_cv` package, CLI commands, diagnostic artifacts, CSV review workflow and HTML batch report. The App implementation was not edited. Normal desktop execution reads its own copied reference resources in `config`; it does not invoke Swift/C++ or require an App build.

## Implementation comparison

| Area | Working iOS behavior | Desktop update |
| --- | --- | --- |
| Rearranged-board calibration | Match fixed sea/harbor artwork while excluding movable land tiles | `calibration.py` now defaults to the same masked SIFT/RANSAC registration; explicit full-layout references remain available for unchanged arrangements |
| Manual corners | Six outer sea-frame corners; retain the selected starting corner while refining geometry | Same refinement and 60-degree orientation selection; reject reversed/crossed corners, hex centers and edge midpoints; `calibration_checks.py` verifies real hex-edge alignment |
| Wrong or incomplete photo | Distinct wrong-board and missing-image-content errors | Same 15-of-19 edge-support check, land/coast coverage, nine harbor-region coverage checks and tolerances; optional sea-frame cropping can continue |
| Token detection | Hough circles, cream/near-neutral support, coherent circular rim, refined crop | Ported into `token_detection.py`; reduces false circles on pale terrain and supports white-balance changes |
| Number ink/orientation | Circular red hue handling, ink components, pip geometry and rotated templates | Ported into `number_recognition.py`, including red near both 0 and 180 in OpenCV HSV |
| Ambiguous digits | Pip support can validate the top readable glyph; uncertainty remains unknown | Same score/margin/pip-distance thresholds; no inventory-driven number guessing |
| Digit library | Fixed normalized Tinos font prototypes | Identical manifest and 20 glyph PNGs copied into desktop `config/Templates`; default no longer depends on installed system fonts |
| Terrain | Local pale-border normalization, center/token/occlusion exclusion, five color/texture features | New `appearance.py` plus updated `terrain_recognition.py`; identical scales and 152 reference exemplars from eight original empty-board photos |
| Desert handling | An accepted visible number is evidence against Desert; missing number does not imply Desert | Same local-evidence rule, with no forced inventory correction |
| Robber | CV occlusion is only a candidate; actual Robber is a separate reviewed field | Predictions preserve possible occlusion. Confirmation requires one explicit Robber tile and does not erase an underlying number or change terrain |
| Invalid correction | Terrain and Token errors separately list extra/missing counts | `validation.py` and `confirmation.py` return the same categories; invalid confirmation remains callable and reports the reasons |
| Whole-board review | Explicit user confirmation can attest a whole-board review | CLI `--all-reviewed` explicitly attests review; orientation, Robber and all value/inventory checks still apply |
| Controller JSON | `board_config_v1`, zero-based IDs, explicit Desert null, Robber ID, 8 KiB maximum | New `confirm` command exports the same wire contract; prediction JSON remains a separate diagnostic record |
| Preserve work | Corrections stay separate from model predictions | Confirmation never rewrites prediction records; existing CSV review is preserved; a different image/grid cannot silently reuse the same reviewed output folder |

## What remains platform-specific

- The iOS App has SwiftUI editing, zoom, model selection, image compression for cloud requests, Gemini API calls, system Share/AirDrop and editing-session Undo/revisions. The original desktop package is a local traditional-CV CLI, so these phone UI/cloud features were not recreated as a new desktop application.
- Desktop keeps full EXIF-oriented source pixels to preserve existing manual-coordinate files. The phone prepares/resizes imported photos before its bridge. Both use the same canonical 1100 x 1100 recognition geometry.
- Each successful CLI confirmation creates a new board UUID at revision 1. The phone increments revisions within its persistent editing session. Both produce the same schema.
- Desktop retains opt-in legacy raw-HSV profiles, explicit fonts, labeled real-token templates and bare-reference appearance-change checks for backward compatibility. Default recognition uses the mobile-equivalent resources and logic.
- Neither this desktop update nor the existing iOS Share sheet implements direct ESP32 BLE/GATT transport.

## Verification results

### Unit/integration tests

34 tests pass. Coverage includes projective transforms, degenerate/reversed/crossed corners, wrong blue polygons without hexes, manual hex-center/edge-midpoint/translation errors, orientation-preserving manual refinement, allowed outer-frame cropping, rejected land/harbor cropping, color hue wraparound, exclusion masks, synthetic rotated digits, absent glyphs, terrain/profile-version mismatches, precise inventory errors, Robber independence, CSV correction/export, review preservation and JSON validation.

`ruff check` and `ruff format --check` pass. All 21 successful parity-run diagnostic board JSON files validate against the updated diagnostic schema. Controller schema validation is included in the confirmation tests.

Logs: `outputs/desktop_sync/unit_tests.log`, `outputs/desktop_sync/parity_run.log`.

### Image comparison with the App native algorithm

The optional `tests/run_mobile_parity.py` invokes the existing App native runner read-only and writes all results under desktop `outputs/desktop_sync/parity`. This compares the same native CV implementation used by the App on a Mac; it is not a new physical-iPhone performance test.

23 cases were tested: eight original empty-board photos, five numbered photos and ten number5-derived lighting/resolution/blur/JPEG/rotation variants.

| Check | Result |
| --- | --- |
| Accepted / rejected cases | 21 accepted on both platforms; the same two photographs rejected |
| Terrain prediction agreement, accepted cases | 399 / 399 tile predictions agree |
| Number agreement including null, accepted cases | 396 / 399 tile predictions agree |
| Original `number1`, `number2`, `number5` | Each has 19/19 terrain and 19/19 number-or-null agreement with the native algorithm; all 18 visible numbers are accepted |
| Identical native token PNG crops fed to Python | 234 / 234 digit decisions agree with native results |
| `number3` | Both reject missing harbor image coverage |
| `number4` | Both reject the clipped/unsupported frame |
| Known development-label cases | No wrong accepted Python number; uncertain values remain unknown |
| Observed Python time | Approximately 0.46–0.68 seconds per accepted case on this Mac, including diagnostic output writes in this run; not an iPhone latency claim |

The source-image labels inherited from App tests are assistant visual development annotations. The earlier user-reviewed Numbers worksheet was not converted into these labels. These figures establish regression behavior and cross-platform agreement, not independently measured generalization accuracy.

### Remaining stress-case differences

Python uses OpenCV 5.0; the native runner uses OpenCV 4.12. Registration/circle localization can differ slightly before the identical recognition rules are applied. Feeding identical token crops isolates digit decision logic, and all 234 decisions agree. The full-pipeline differences are retained in `summary.json`, not hidden by changed predictions:

| Variant | Python / native difference |
| --- | --- |
| Cool color shift | `r0c2`: Python accepts 6; native leaves unknown |
| Lighting gradient | `r0c1`: Python accepts 3; native leaves unknown |
| Blur | `r1c1`: Python leaves unknown; native accepts 10 |

A few empty-board photographs also differ in circle/possible-occlusion flags, without changing terrain or number outputs. Those flags remain diagnostics and cannot automatically set Robber or approve a controller configuration.

Blur still reduces quality: the blurred development case matches 18/19 terrain annotations and 13/18 visible numbers in Python. The 1000-pixel case accepts 16/18 numbers. Better robustness does not recover information destroyed by low resolution or blur.

## number5 before and after

The saved original Python pipeline rejected `number5.jpg` because the detected frame was clipped, both with its old default calibration and the original full-layout reference attempt. The updated default successfully uses `automatic_frame`, preserves the visible land/coast/harbor regions and produces 19 terrain plus 18 visible number predictions agreeing with the development annotations and App output.

A separate controlled comparison feeds the **same new homography** into the saved old classifiers to isolate recognition improvements:

| Classifier on the same calibrated source pixels | Old Python | Updated Python |
| --- | --- | --- |
| Terrain matching development annotations | 9 / 19 | 19 / 19 |
| Visible numbers matching annotations | 13 / 18 | 18 / 18 |
| Accepted numbers | 14, including one incorrect value | 18, all matching the annotations |

This controlled comparison is not the old end-to-end result: the old end-to-end pipeline failed calibration. Evidence is saved in `outputs/desktop_sync/baseline_comparison.json` and `outputs/desktop_sync/before_source/`.

## Where to inspect and run

- Full HTML demo: `outputs/desktop_sync/demo/index.html`.
- number5 alignment: `outputs/desktop_sync/number5/grid_overlay.jpg`.
- number5 predictions: `outputs/desktop_sync/number5/annotated_board.jpg` and `board.json`.
- Cross-platform per-case evidence: `outputs/desktop_sync/parity/summary.json`.
- Exact running/review/export commands: `README.md`.

The original `outputs/review.numbers`, archived demo results and App source files were preserved. SHA-256 comparison verified that 78 App code/test/script/non-secret resource files were unchanged. Credentials were not copied or read for this work. No Git push or firmware changes were performed.
