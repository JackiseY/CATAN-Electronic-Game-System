# CATAN Traditional Computer Vision

Python/OpenCV board recognition for ECE 49022. The desktop implementation retains its original `catan_cv` CLI and Python framework. Its default calibration, token and terrain recognition logic now follows the iOS App's `CVCore` implementation (desktop synchronization: 2026-11-22).

This code is independent of ESP32 firmware. Recognition is local and makes no network requests. The App sources have not been changed by this synchronization.

## Run a photograph

From the `board_recognition` directory:

```bash
.venv/bin/python -B -m catan_cv recognize \
  --image testing_images/our_board/with_number/number5.jpg \
  --output outputs/desktop_number5
```

Open `outputs/desktop_number5/grid_overlay.jpg` to check homography alignment and the top row. Open `annotated_board.jpg` for terrain/number predictions, and `board.json` for diagnostics. The original photo with the projected grid is `source_references.jpg`.

For a different photo, change `--image` and use a different `--output` directory. The default uses only the fixed sea/harbor artwork as a reference; it does not assume the land tiles stayed in the old arrangement.

For a new Python environment:

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python -m pip install -r requirements-dev.txt
```

The local environment uses Python 3.15 and OpenCV 5.0. The App native library uses OpenCV 4.12. The same logic does not guarantee byte-identical intermediate image operations across these versions. See [the synchronization report](DESKTOP_SYNC_REPORT.md) for measured agreement and limitations. `requirements-lock.txt` records the existing desktop runtime versions.

## Pipeline and the two checkpoints

```text
Photograph -> EXIF orientation correction
  -> CHECKPOINT 1: calibration
     sea-frame artwork registration (or explicit unchanged-layout reference)
     / six manually selected outer sea-frame corners
     -> homography -> 1100 x 1100 canonical board
     -> verify actual hex edges, land, coastline and harbor-region coverage
  -> CHECKPOINT 2: recognition
     token circle + cream interior + coherent rim
     -> ink segmentation -> pip orientation -> normalized glyph/template match
     local pale-border color correction -> masked color/texture features
     -> nearest terrain appearance exemplar
  -> paired terrain/number records + occlusion candidates + inventory diagnostics
  -> human review of values, Robber and physical orientation
  -> validated board_config_v1 JSON
```

### Calibration

- The shared grid uses 19 pointy-top hexes in rows **3–4–5–4–3**. Tile IDs are zero-based, `r0c0` through `r4c2`.
- Canonical size is 1100 x 1100, center `(550, 550)`, tile radius 90, outer sea-frame radius 500.
- Default sea-frame SIFT registration masks out rearrangeable land tiles. It uses a ratio test, RANSAC, inlier coverage and residual checks. `automatic_frame` can succeed when a geometric boundary is partly clipped.
- `--reference PHOTO` explicitly requests full-layout reference registration. Use it only for an unchanged land arrangement. `--bare-reference` retains the optional desktop-only appearance-change occlusion diagnostic for an empty reference with that same layout; it is not enabled by default.
- `--no-frame-reference` disables the bundled frame-artwork reference for boundary/manual geometry testing. Boundary-only geometry remains ambiguous modulo 60 degrees.
- A low corner-fit residual alone does not prove alignment. Unrefined manual calibration checks long hex-edge segments; all modes check support for the expected hex layout.
- Wrong board/hex geometry reports **Please provide the correct board**. Missing land, coastline or harbor regions report **Please provide a complete image**. A cropped outer frame may pass when all required content remains visible.
- Harbor checks test geometric image coverage for this board edition. They do not identify harbor ratios/resources or guarantee that no object covers a harbor.

Calibration only:

```bash
.venv/bin/python -B -m catan_cv calibrate \
  --image testing_images/our_board/with_number/number5.jpg \
  --output outputs/calibration_number5
```

Manual points:

```bash
.venv/bin/python -B -m catan_cv select-points \
  --image testing_images/our_board/with_number/number5.jpg \
  --output config/manual_number5.json
.venv/bin/python -B -m catan_cv recognize \
  --image testing_images/our_board/with_number/number5.jpg \
  --manual-points config/manual_number5.json \
  --output outputs/manual_number5
```

Click the **six outer blue sea-frame corners**, clockwise, starting at the physical top-left anchor. Do not click hex centers, token centers or edge midpoints. Press `U` to undo, Enter to save, Escape to cancel. Frame artwork can refine imprecise taps while retaining the selected starting corner. Check the grid afterward.

Manual JSON retains the existing desktop contract: `source_points` and `canonical_points` in pixels. Source coordinates refer to the full EXIF-oriented photo; desktop does not silently resize it. Four or more explicit correspondences remain supported, with content/alignment checks. The ordinary six-corner workflow is shared with the App. Phone taps are normalized UI coordinates and are converted to pixels by its bridge.

### Terrain, tokens and Robber

1. Locate token circles using Hough candidates, a cream/near-neutral interior, coherent rim gradients and center/radius limits. Refine the winning circle and mask its rim.
2. Segment token ink, separate glyph/pips, rotate using pip-row geometry and normalize the glyph. Recognize red ink on both sides of the HSV hue boundary.
3. Compare against the **same bundled Tinos glyph PNGs used by the App**, using Dice overlap and symmetric chamfer distance. Score >= 0.65 and margin >= 0.06 accepts a glyph. If only the margin is ambiguous, reliable pip geometry may support the same top glyph candidate when score >= 0.75 and its pip-compatible margin >= 0.06. Pips never select an unrelated digit or fill a missing glyph.
4. Use the pale border of each hex for local color normalization. Sample a smaller inner polygon excluding the center, token, possible foreground and invalid pixels.
5. Match five features: circular hue, median saturation, median value, value standard deviation, and 90th-minus-10th percentile value. The same feature scales and 152 appearance exemplars from eight original empty-board captures are used on both platforms. These exemplars were visually annotated during App development; they are not independent evaluation labels.
6. An accepted local number is evidence against Desert. A missing number is not evidence that a tile is Desert. Inventory counts never rewrite predictions.
7. Native CV reports **possible occlusion**, not confirmed Robber identity. The user selects exactly one Robber tile for export. Robber placement does not change terrain or erase its underlying number. An obscured unreadable number remains unknown until the user supplies it.

Similarity scores are not probabilities. `probability_dots` is the standard Catan dice-frequency dot count, not model confidence.

No system fonts are needed for default digit recognition. `config/Templates` contains the same normalized font prototypes as the App, with `config/Tinos-LICENSE.txt`. Explicit `--font` and human-labeled `--templates` directories remain supported. The previous terrain prototypes are preserved in `config/terrain_profiles_legacy.json`; selecting them explicitly uses the legacy raw-HSV feature extractor. Default v2 profiles require v2 normalized features, preventing accidental feature/profile mixing.

## Review and controller JSON

Recognition creates **predictions**, never an automatically approved controller configuration. `board.json` therefore keeps `validation.ready_for_controller=false`.

Inspect the grid and photo. Edit a copy of `review.csv`:

- `verified_terrain`: `forest`, `pasture`, `fields`, `hills`, `mountains`, `desert`.
- `verified_number`: an allowed number, or explicit `null` for Desert. Blank correction fields retain the prediction during confirmation.
- `verified_robber`: `yes` for exactly one tile; alternatively provide `--robber r2c3`.
- `verified`: `yes` for each tile checked against the photo.

```bash
.venv/bin/python -B -m catan_cv confirm \
  --result outputs/desktop_number5/board.json \
  --review outputs/desktop_number5/review.csv \
  --orientation-confirmed \
  --robber r2c3 \
  --output outputs/desktop_number5/catan_board.json
```

If you personally checked the entire displayed board and all predictions are correct, `--all-reviewed` attests whole-board review without filling every CSV row:

```bash
.venv/bin/python -B -m catan_cv confirm \
  --result outputs/desktop_number5/board.json \
  --orientation-confirmed --all-reviewed --robber r2c3 \
  --output outputs/desktop_number5/catan_board.json
```

Use the actual Robber location and verify physical orientation before passing these flags. The command still checks all 19 IDs, terrain inventory, token inventory, Desert/null rules and Robber selection. Errors separately list **Terrain error / Token error, Extra / Missing**. It never guesses which tile must change. A failed attempt leaves an existing export intact.

The export matches the App: `schema=board_config_v1`, UUID `board_id`, `revision`, `layout=standard19`, `orientation=user_anchor_v1`, `robber_tile_id`, and `tiles` with `id`, `terrain`, `number`. Desert is explicit JSON null. Payload limit is 8 KiB. Each CLI confirmation creates a new immutable board snapshot/UUID at revision 1; the mobile UI additionally maintains an editing/Undo session. See `config/board_config.schema.json`.

This produces a real JSON file. It does not implement ESP32 Bluetooth transport. AirDrop/iOS Share and mobile UI controls remain App features.

## Artifacts and reproducibility

| File in each recognition output | Purpose |
| --- | --- |
| `source_references.jpg` | Original image with projected corners and hexes |
| `calibrated.jpg`, `grid_overlay.jpg` | Homography output and alignment preview |
| `annotated_board.jpg`, `token_detections.jpg` | Predictions and detected circles |
| `terrain_only.jpg`, `terrain_sampling_mask.png` | Pixels selected for normalized feature extraction; preview displays their original colors |
| `tiles/<id>/` | Original tile, token/glyph/ink, interior and exclusion masks |
| `board.json`, `calibration.json`, `diagnostics.json` | Detailed predictions, geometry and provenance |
| `review.csv`, `hsv_features.csv` | Human correction worksheet and feature diagnostics |
| `failure.json` | CLI failure details when calibration/recognition fails |

An existing review CSV is never overwritten. Reusing a reviewed output directory for a different source or substantially different grid orientation is rejected. Use a new output directory for a new experiment. Recognition now records a source SHA-256; legacy results lacking a hash cannot establish whether the source bytes were subsequently replaced.

Batch retains the original HTML report framework:

```bash
.venv/bin/python -B -m catan_cv batch --output outputs/new_demo
```

Open `outputs/new_demo/index.html`. Photos rejected for missing image content are reported in `summary.json`/`failure.json`; a nonzero batch exit status is expected if any case is rejected. Archived `demo_results/` and old `outputs/` describe earlier runs and are not rewritten by this update.

Human-label evaluation and profile fitting remain available:

```bash
.venv/bin/python -B -m catan_cv evaluate --result PATH/board.json --labels PATH/verified.csv --output PATH/evaluation.json
.venv/bin/python -B -m catan_cv fit-profiles --result PATH/board.json --labels PATH/verified.csv --output PATH/profiles.json
```

For evaluation/training, fill explicit verified terrain and number values; blank fields are not ground truth. The prior user-reviewed `outputs/review.numbers` worksheet is preserved and has not been converted or silently treated as labels for a different arrangement. Use separate images for independent validation; training-image agreement is not generalization accuracy.

## Tests and code map

```bash
.venv/bin/python -B -m unittest discover -s tests -v
.venv/bin/ruff check --no-cache catan_cv tests
.venv/bin/ruff format --no-cache --check catan_cv tests
# Optional development comparison: requires the existing App/.build/native_runner.
.venv/bin/python -B tests/run_mobile_parity.py
```

| Python files | Responsibility / mobile counterpart |
| --- | --- |
| `board_detection.py`, `calibration.py` | Blue boundary, reference/frame registration, manual refinement / `CVCore.cpp` |
| `calibration_checks.py` | Manual edge alignment and land/coast/harbor coverage / `CVCore.cpp` |
| `hex_grid.py` | Shared IDs, centers, polygons and masks / `CVCore.cpp`, `Board.swift` |
| `token_detection.py` | Token/rim localization and possible occlusion / `CVCore.cpp` |
| `number_recognition.py` | Glyph, ink/pip evidence, templates, abstention / `CVCore.cpp` |
| `appearance.py`, `terrain_recognition.py` | Local illumination correction and terrain features/matching / `CVCore.cpp` |
| `validation.py`, `confirmation.py` | Inventory discrepancies, human review, Robber and controller export / `Board.swift`, `BoardExport.swift` |
| `pipeline.py`, `__main__.py`, `export_json.py` | Original Python orchestration/CLI and diagnostic JSON |
| `report.py`, `robustness.py`, `evaluation.py` | HTML review, cross-photo consistency, explicit-label evaluation/training |

Desktop execution uses only its own `catan_cv` and `config` resources. It does not call the App executable or depend on its build for normal operation. The optional comparison script invokes the native runner solely as a test oracle. This update synchronizes the traditional recognition pipeline and applicable review/export rules; it does not introduce a desktop Gemini client, phone UI or Bluetooth stack.
