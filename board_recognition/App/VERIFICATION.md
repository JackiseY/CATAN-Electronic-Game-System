# Phase 1 verification — November 19, 2026

Historical baseline. See [the current update](PHASE2_VERIFICATION.md) for frame-only recovery, harbor-region coverage, Mllm navigation and UI testing. The old number5 rejection below is superseded.

## Executed checks

| Check | Observed result |
| --- | --- |
| iPhone arm64 compile/link | Xcode 27.0 Debug build succeeded with signing disabled, including after the XCFramework change |
| Apple Silicon Simulator compile/link | arm64 iOS Simulator Debug build succeeded using the new XCFramework |
| Simulator installation and launch | Installed and launched on iPhone 18 Pro / iOS 27.0; home screen visually verified. Full recognition/edit interactions on Simulator remain to be exercised |
| Bundle packaging | CFBundle identifier and all required assets/templates verified; source Resources are packaged under AppResources to prevent legacy bundle-layout detection |
| Swift board + Gemini contract checks | 48 checks passed; includes pips, ID validation, inventory gate, revisions, confirmation invalidation, explicit Desert null, wire JSON, coordinate conversion, placeholder rejection and response failures |
| Local persistence | Save/restore, photo assets, immutable raw predictions, stale-save prevention, independent CV/Gemini files, and corrupt-file rejection passed |
| Image preparation | Upright JPEG byte preservation, invalid-image rejection, EXIF rotation and 4096-pixel downsampling passed |
| Native/OpenCV vs unchanged Python | Nine project photographs processed successfully using the same Tinos templates; terrain and number values (including nulls) agree on all 19 tiles in each case |
| Numbered development photograph | 19 terrain predictions; 18 circles; 16 accepted number values; `r1c1` (candidate 12) and `r3c0` (candidate 3) remain unconfirmed; Desert remains null |
| Bare-board photographs | No accepted number values, as expected for the eight photographs without tokens |
| Manual calibration | Valid six-corner input accepted; degenerate repeated corners rejected |
| Failure handling | Blank image rejected rather than replaced with a guessed board; three hosted iOS XCTest regression tests passed on iPhone 18 Pro / iOS 27.0, including number5 calibration rejection and 32 repeated native errors |
| Original desktop regression tests | All 21 existing unit tests passed, run with bytecode writing disabled |
| Desktop preservation | SHA-256 comparison confirms all 19 desktop Python source/config/test files unchanged; also compared against published commit `628ad579f3c362d304f47de611d0766805a580bf` |
| Key handling | `GeminiConfig.local.json` contains only the placeholder and is ignored by Git; no live API request made |

Detailed case values are in `Tests/native_parity_results.json`. Native timing in that file was measured on this Mac using the shared C++ engine, not on an iPhone. The native runner compiles the same `CVCore.cpp` source used by the iOS target. The bridge uses OpenCV image decoding after the shared ImageIO normalization step.

The desktop's original font-search configuration accepted 18 numbers in the numbered development photo. The app's fixed OFL Tinos prototypes accept 16 at the same score/margin thresholds. The two uncertain candidates are intentionally withheld for manual review. The parity comparison reruns Python with these same Tinos assets; it is not a claim that app predictions are identical to every historical desktop-font configuration.

These are development-image parity and implementation checks, not held-out accuracy measurements. The original photos are a single known board arrangement. An accepted homography does not establish generalization to new arrangements or absolute physical orientation.

## Not yet executed

- Installation, touch interaction, photo-library permissions, HEIC imports, memory/thermal measurements and timing on a real iPhone.
- Full interactive Simulator smoke test (import, native recognition, edits and JSON export). Basic installation, launch and home-screen rendering have now been verified on iOS 27.0.
- A live Gemini request with the user's key and account-enabled model. Request construction and response parsing were checked without network calls.
- Independent accuracy evaluation on new, labeled photographs with different lighting, arrangements and Robber positions.
- Camera capture, BLE transfer, ESP32 validation or product display integration. These are subsequent phases.

## First iPhone smoke test

1. Select a signing team and your physical iPhone in Xcode. Build and Run `BoardRecognition`.
2. In Traditional CV, choose **Sample → Run CV**. Expect 19 hexes. Inspect the Grid preview and zoom it; compare `r0c0` through `r4c2` with the photograph.
3. Open the two uncertain numbered tiles, compare their crops, and enter the independently checked numbers. Do not use inventory counts to decide unreadable values.
4. Set the Robber on the photographed tile. Move it to another tile and verify that only one badge is shown while the underlying terrain/number stays unchanged; use Undo to restore it.
5. Check every tile, confirm orientation, then confirm the board. Export JSON and check 19 IDs, a single robber_tile_id, no HSV/image data, and explicit null only on Desert.
6. Change a number and verify that confirmation/export becomes unavailable. Undo and confirm again; an old confirmation must not return automatically.
7. Close and reopen the app; verify the draft, edits, images and revision restore. CV and Gemini drafts must remain separate.
8. Import a new photo through Photos and Files. Try a rotated photo, a complete new arrangement with reference disabled, and an invalid photo. On calibration failure, select six valid corners or replace the image. Check that the interface remains responsive during processing and cancellation never applies an older result.
9. Open Gemini. The placeholder must fail before any request. Enter your own key and an enabled model, then explicitly tap **Send photo to Gemini**. Review the row/column mapping and all returned values. No homography or crop precision is claimed for this path.

Record the target iPhone model, iOS version, build revision, observed end-to-end latency, corrections needed, and any failure screenshots before enabling the next integration phase.

## November 19 crash correction

The `number5.jpg` Run CV crash with reference disabled was an Objective-C/Swift error-lifetime bug. The bridge assigned an autoreleasing `NSError **` inside an inner autorelease pool, which drained before Swift retained the error. The bridge now owns the error strongly outside that pool and assigns the out-parameter after the pool drains. JSON serialization errors use the same lifetime-safe path. The recognition algorithm and calibration thresholds were not changed.

The hosted `BoardRecognitionTests` target runs the actual app bridge and model on iOS Simulator. All three tests passed: repeated invalid-image errors (32 iterations); normalization and calibration rejection of the original number5 fixture followed by successful sample recognition; and BoardStore retaining the imported photo, showing the calibration error, clearing the busy state and offering a retry. Both final Simulator tests and the unsigned iPhone build passed. The original 19 desktop source/config/test files still match their SHA-256 baseline.

For this fixture, automatic calibration reports a clipped sea-frame corner. This is a detector result, not a verified ground-truth assessment of the photograph. The repaired app reports that error instead of terminating. Retake with the complete outer frame and a margin, or select all six correct visible frame corners manually. The bundled reference is for its original unchanged layout and should remain disabled for rearranged boards. These checks do not replace an interactive photo-picker/edit/export smoke test or a physical-device test.
