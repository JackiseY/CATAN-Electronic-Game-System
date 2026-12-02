# App recognition robustness update

Date: November 20, 2026. Scope: board_recognition/App only.

## Findings and changes

The original number5 calibration already aligned the land grid. Most terrain failures came from approximate raw-HSV prototypes: gray Mountains had unstable hue, lighting changed saturation/brightness, and Fields/Hills often resembled the Desert prototype. Number detection found cream circles, but some red glyphs crossed the HSV hue wraparound and were compared with black-digit templates. Other readable glyphs had small margins against numbers with incompatible probability-dot counts. On a second capture, a cream-colored field texture outranked the real token circle.

The app now follows this sequence:

```text
ImageIO orientation/size normalization
  -> existing frame/manual homography and coverage checks
  -> cream/neutral circle candidates + coherent rim scoring
  -> token crop -> ink extraction -> pip-guided rotation
  -> red/black glyph matching + optional pip-supported acceptance
  -> local beige-border color normalization for each land hex
  -> masked HSV + brightness-variation appearance matching
  -> editable board -> existing human review/confirmation -> JSON
```

### Terrain

For each hex, sample the beige border annulus between 0.82 and 0.98 of the hex radius. Use each BGR channel's 75th percentile as a local illumination reference. Scale toward 220, with a lower bound of 40 on the denominator. This reduces local shadow and color-cast effects; it assumes this board edition's beige borders and cannot undo clipped highlights.

Sample the inner 0.74-radius polygon, exclude the central 46 canonical pixels plus detected token/occlusion masks, and reject extreme dark/glare pixels. Compute saturation-weighted circular hue, median saturation, median value, value standard deviation and value 90th-minus-10th percentile. Compare these features with exemplars using scales [5, 140, 100, 10, 25]. Hue distance wraps at 180 and is attenuated for low saturation. A positively recognized number excludes Desert as a terrain candidate; an absent token does not imply Desert.

The library contains 152 feature vectors from the eight existing board_no_number photos. Their labels were visually reviewed by the developer assistant and recorded with source hashes in Resources/terrain_profiles.json. They are not independently user-verified. No numbered target photograph is an appearance exemplar, and no target row/column or desired terrain count determines the prediction. These eight captures are calibration data, so agreement on them is not held-out accuracy.

### Numbers

- Cream support also accepts bright, nearly neutral pixels; white token highlights need not have a yellow hue.
- Candidate scoring adds radial-gradient support around the circumference, reducing false circles in Fields artwork.
- Red ink supports both ends of OpenCV hue: below 14 or above 165, with saturation and ink-area evidence.
- The normal threshold is unchanged: glyph score >= 0.65 and margin >= 0.06.
- A supplemental path requires the existing top-ranked glyph, score >= 0.75, valid pip geometry, matching observed dot count, and margin >= 0.06 against the remaining compatible digit. For example, two dots leave 3 and 11 competing. It does not infer a number from dots alone or from missing inventory.
- Merged dots are possible. Strong glyph evidence can still pass without an exact pip count. Diagnostic observed_pip_components is not a guaranteed physical dot count. The UI derives displayed probability dots from the accepted/corrected number.
- Occluded/ambiguous numbers remain unknown. No hidden number is inferred under the Robber.

## Development-image results

The evaluation labels were visually checked by the developer assistant against the photographs and the previous review screenshots. They are not an independently approved ground-truth dataset. number2 and number5 show the same arrangement; synthetic variants are correlated with number5. The numbered images were used to diagnose/tune behavior, so these are development regressions, not a general accuracy claim.

All numbered cases use full-board reference OFF. Existing sea-frame artwork matching remains available for geometry.

| Input | Terrain before -> after | Correct visible numbers before -> after | Wrong accepted numbers after |
|---|---:|---:|---:|
| number1.jpeg | 19/19 -> 19/19 | 15/18 -> 18/18 | 0 |
| number2.jpg | 11/19 -> 19/19 | 11/18 -> 18/18 | 0 |
| number5.jpg, original decode | 9/19 -> 19/19 | 12/18 -> 18/18 | 0 |
| number5.jpg, actual iOS ImageIO preparation | 9/19 -> 19/19 | 13/18 -> 18/18 | 0 |

The iOS-prepared input is orientation-corrected, limited to a 4096-pixel longest side and JPEG-encoded by the same ImagePreparation code used in the app. This matters: resampling changes glyph scores, so original-file results alone do not establish app behavior.

Nine perturbations start from a 2000-pixel copy of the prepared number5 image:

| Variant | Terrain agreement | Correct visible numbers | Wrong accepted numbers |
|---|---:|---:|---:|
| 0.65 brightness | 19/19 | 18/18 | 0 |
| 1.1 brightness + 8 | 19/19 | 18/18 | 0 |
| Warm channel gain | 19/19 | 18/18 | 0 |
| Cool channel gain | 19/19 | 16/18 | 0 |
| Horizontal shadow gradient | 19/19 | 18/18 | 0 |
| 1600-pixel longest side | 19/19 | 17/18 | 0 |
| 1000-pixel longest side | 18/19 | 14/18 | 0 |
| Gaussian blur, sigma 0.9 | 18/19 | 14/18 | 0 |
| JPEG quality 55 | 19/19 | 17/18 | 0 |

The eight empty-board calibration captures produce 19 matching terrain labels each and no accepted numbers. This is a calibration/false-token sanity check. number3 and number4 are still rejected by existing image-coverage checks; this update does not bypass cropped harbor/frame validation.

## Validation and reproduction

Artifacts: .build/robustness/summary.json, regression.log, per-case result.json/overlay.jpg/warped.jpg/token crops, and Xcode result bundles.

```bash
bash Scripts/build_native_tests.sh
.build/prepare_image ../testing_images/our_board/with_number/number5.jpg .build/robustness/number5_prepared.jpg
../.venv/bin/python -B Scripts/check_recognition_robustness.py
```

The optional prepare_image helper is compiled from Sources/Models/Board.swift, Sources/Models/ImagePreparation.swift and Tests/PrepareImage.swift. Apple's encoder may require normal macOS process access. Simulator hosted tests independently cover the actual iOS preparation path.

To rebuild the library, run Scripts/generate_terrain_profiles.py with the same Python environment after building the native runner. The checked-in v2 library bootstraps the run; extracted features are independent of predicted terrain. Re-run the complete image regression after changing the library or extraction code.

- 10 hosted native Simulator tests passed, including exact number5 terrain/number arrays through ImageIO + CVBridge, manual orientation/refinement, invalid corners, cropped images, and exception recovery.
- Two UI regressions passed: sample review/help and six manual taps followed by recognition.
- Simulator and unsigned iPhone builds succeeded. Physical iPhone timing/recognition has not been measured.
- 101 Swift model/API/file/coordinate contract checks passed; no live model-provider call was made.
- Manual fallback geometry checks passed: valid canonical grid accepted, translated grid and edge-midpoint selection rejected.
- 23 image cases were recorded, including two expected coverage rejections and eight calibration images.
- All 19 recorded desktop source/config/test hashes remain unchanged.

Processing times in summary.json are Mac-native diagnostics, not physical iPhone benchmarks. Additional independently labeled arrangements, camera devices, glare and lighting conditions are still needed. Human correction and explicit orientation/Robber review remain required before export.
