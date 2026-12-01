# Calibrated MLLM recognition

Updated November 20, 2026. Implementation is confined to board_recognition/App.

## Workflow

Import photo → local board/harbor validation and homography → horizontal 3–4–5–4–3 grid → user checks alignment and top row (optional 60° rotation) → compressed clean JPEG → explicit Gemini request → whole-board zoom and manual correction → confirmation → JSON export.

Calibration uses sea-frame geometry and artwork, not the fixed terrain arrangement or CV terrain/number predictions. It is a separate native operation, so no terrain/template classification is required to prepare a cloud image. Missing board information blocks upload; six outer sea-frame corners are available as a fallback. A regular hexagon alone cannot establish the intended physical starting corner, so the user must approve orientation. Rotation and corner changes invalidate that approval and old recognition results.

The bridge renders directly from the imported image at 2200×2200 instead of enlarging the existing 1100-pixel CV result. Compression creates a separate JPEG, preserving the complete canonical frame and harbor regions. It tries quality 0.90, 0.84, then 0.78; if necessary it reduces the longest dimension to 2000, 1800, then 1600. Uploads are capped at 1,536,000 bytes before base64. No metadata or grid labels are uploaded. The prepared source photo used by Traditional CV remains unchanged.

The Gemini prompt fixes image orientation, five-row layout and approximate tile centers. This reduces layout ambiguity but cannot guarantee model accuracy. The displayed response time is the API round trip; the in-progress elapsed timer includes upload and waiting, not a claimed server progress percentage. No automatic retry is made.

## Review

Tap a hex, then tap its photo for a full-screen view. Pinch up to 6× and drag to inspect the full calibrated board. No MLLM tile segmentation is performed. The title retains the selected tile ID. The original photo remains available in the calibration panel. New drafts save the exact calibrated JPEG used for inference, so editing after reopening uses the same orientation. A restored draft must be recalibrated before another cloud request; legacy drafts without a calibrated image retain their source photo for review.

## Verification

- The number5 iOS path produced a 2200×2200 JPEG of 1,533,059 bytes from a 4,802,430-byte prepared source (about 68% smaller). Base64 transport size decreases by the same proportion.
- Re-reading the compressed calibrated number5 with the existing local recognizer retained all 18 visible numbers and their expected positions. This is a development-image readability regression check, not a measurement of Gemini accuracy or general compression quality.
- 13 hosted Simulator tests passed, including existing native recognition, incomplete/wrong board rejection, calibrated compression, rotation, and the calibration/orientation upload gate.
- UI tests cover calibration before upload, invalidating orientation after rotation, calibration preview, and whole-board review with pinch zoom and pan. A first-open preview state issue found during testing was corrected using an item-driven sheet.
- Offline Gemini network tests and 101 board/API/export/coordinate checks passed. Image checks cover the cloud dimension/byte cap, malformed data, original-JPEG preservation and EXIF handling.
- No live Gemini request was made during these automated checks; account/network latency and live recognition quality still need the user's test.

## Code map

- Sources/Native/CVCore.cpp / .hpp: shared calibration extracted from recognition, preserving the Traditional CV pipeline.
- Sources/Native/CVBridge.mm / .h: calibration-only entry point, canonical rotation, clean 2200-pixel render and review overlay.
- Sources/Models/ImagePreparation.swift: bounded cloud JPEG compression separate from CV preparation.
- Sources/Models/BoardStore.swift: calibration lifecycle, orientation gate, upload of the calibrated JPEG, stale-result protection and elapsed-time state.
- Sources/Models/GeminiService.swift: fixed calibrated-image coordinate instructions and result description.
- Sources/Views/ContentView.swift: calibration, rotation, upload-size preview, direction confirmation and request timer.
- Sources/Views/BoardView.swift: whole-board photo in MLLM tile review with full-screen zoom.

Test logs and Simulator result bundles are under .build/gemini and are local build artifacts.

## Whole-board confirmation update

The explicit MLLM robber_position now initializes the draft Robber marker. This does not infer a Robber from native CV occlusion candidates. Reset restores the model's Robber suggestion; manual correction remains available. Confirm board acts as the user's whole-board review acknowledgement for MLLM, eliminating the separate per-hex reviewed prerequisite while retaining orientation, terrain/token inventory, unknown-value and missing-Robber checks. Failed confirmation does not mark tiles reviewed or enable export. The resulting JSON includes robber_tile_id. Traditional CV keeps its existing review behavior.

Verification: 110 model/API/export checks cover direct Robber placement, whole-board confirmation, exported Robber ID, reset, and rejected orientation/inventory/missing-Robber cases. The dedicated Simulator UI test confirms and previews JSON without opening a hex. No live API request is used by these tests.
