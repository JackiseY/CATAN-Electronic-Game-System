# Catan iOS Companion

An iPhone app for turning a photographed standard 19-hex Catan board into an editable board and a reviewed `board_config_v1` JSON file. The display name is **Catan**; the Xcode target is **BoardRecognition**. UI text, source comments, and public documentation are in English.

The app provides two independent workflows:

- **Traditional CV:** on-device OpenCV calibration, terrain features, token matching, review, and export. Recognition does not require a network connection.
- **MLLM → Gemini:** local calibration and image compression, an explicit user-triggered API request, whole-board review with zoom, and the same export contract. ChatGPT and Claude are navigation placeholders, not implemented integrations.

This directory is self-contained for iOS builds. It does not run or modify the desktop Python recognizer or ESP32 firmware. Python is a developer tool only; the installed app contains no Python runtime.

## Workflow

```mermaid
flowchart TD
    A[Import photo from Photos or Files] --> B[Normalize orientation and image size]
    B --> C{Recognition mode}
    C -->|Traditional CV| D[Automatic or six-corner homography]
    D --> E[Check hex alignment and image coverage]
    E --> F[Detect tokens and possible occlusion]
    F --> G[Match digits and classify masked terrain features]
    C -->|Gemini| H[Local homography and top-row confirmation]
    H --> I[Compress clean calibrated JPEG]
    I --> J[User sends photo to selected Gemini model]
    J --> K[Validate response coordinates and values]
    G --> L[Review editable hex board]
    K --> L
    L --> M[Correct terrain, number, and Robber as needed]
    M --> N{Orientation and board rules valid?}
    N -->|No| M
    N -->|Yes; user confirms| O[Preview JSON, name file, and share]
```

## Build from a fresh checkout

Requirements: macOS, Xcode with an iOS SDK, Python 3 for the project generator, and an iPhone with iOS 17 or later. Simulator builds currently target Apple Silicon. The December 2026 audit used Xcode 27.0; the minimum deployment target is not a claim that every older device has been tested.

Clone the published branch, then enter the App directory:

```bash
git clone --branch jackie/ios-companion-app --single-branch \
  https://github.com/JackiseY/CATAN-Electronic-Game-System.git
cd CATAN-Electronic-Game-System/board_recognition/App
```

The same branch is also published in `kothariansh/Senior-Design`. Cloning either
repository gives the same iOS source at this release. Subsequent updates must be
pushed explicitly to each repository; GitHub does not keep branches synchronized.

Run these commands **from this App directory**:

```bash
bash Scripts/setup_dependencies.sh
open BoardRecognition.xcodeproj
```

The setup script downloads the official OpenCV **4.12.0** device framework and verifies its SHA-256 digest. The generated Xcode project and downloaded dependencies are intentionally ignored by Git. The generator preserves local signing choices on subsequent runs.

In Xcode:

1. Select **TARGETS → BoardRecognition → Signing & Capabilities**.
2. Enable automatic signing, choose your own Team, and use an available Bundle Identifier if necessary.
3. Connect and unlock the iPhone, trust the Mac, enable Developer Mode, and select the actual phone as the destination.
4. Press **Run**. Start with **Traditional CV → Sample → Run CV**.

A free Personal Team provisioning profile expires after seven days. Rebuild and reinstall with Xcode to renew it; expiration does not indicate a recognition bug. See [Apple's account guidance](https://developer.apple.com/help/account/basics/about-your-developer-account/).

For an Apple Silicon Simulator, install an iOS runtime through Xcode and prepare its separate OpenCV slice (requires CMake):

```bash
bash Scripts/setup_simulator.sh
open BoardRecognition.xcodeproj
```

The first source build can take several minutes. The resulting XCFramework contains separate device and Simulator slices; do not link an iPhone-only framework into Simulator.

## Calibration and recognition

Images are normalized to upright pixels, with a 64 MiB input limit and a 4096-pixel maximum side. Upright JPEGs within that limit retain their bytes for stable token scores. Image selection may download an iCloud original; this is separate from local CV processing.

**Automatic calibration** uses the blue sea-frame boundary and, when available, matches sea/harbor artwork with SIFT + RANSAC. Matching frame artwork excludes the rearrangeable land tiles. **Use project-board reference** matches the complete bundled layout and is intended only for that unchanged layout.

**Six manual corners** means the six outer blue sea-frame vertices, clockwise from the physical top-left anchor. Do not select hex centers, individual land-tile corners, or edge midpoints. The information button illustrates the selection. Degenerate points, poor fits, missing land/coast/harbor regions, and unsupported hex alignment produce actionable errors. Slight outer-frame trimming can be accepted when required regions remain visible. Coverage checks do not prove that harbor text is readable or unoccluded.

The canonical image is 1100 × 1100, with rows **3–4–5–4–3** and zero-based tile IDs. A hexagonal frame has rotational ambiguity: verify the grid's physical top row before confirming.

- **Terrain:** normalize illumination using the local tile border; mask the token, center, possible occlusion, and invalid pixels; compare HSV and texture statistics with bundled appearance exemplars. Inventory never supplies terrain labels.
- **Numbers:** locate the cream disc, normalize digit ink, compare rotated glyphs with bundled Tinos prototypes, then combine similarity, ink color, pip evidence, and the margin over competing digits. Ambiguous digits remain unknown. These scores are similarities, not calibrated probabilities.
- **Robber:** local CV flags possible obstruction for human review; it does not assert that every obstruction is the Robber. Gemini may return a Robber position, which is displayed for review. Robber placement does not overwrite the underlying terrain or number, and a hidden number is not inferred from inventory.

## Review and export

Tap a hex to edit its terrain, number, or Robber placement. Traditional CV shows the calibrated tile crop; Gemini shows the whole calibrated photo with full-screen zoom. Pips are derived from the chosen number. Undo and Reset are available; any edit invalidates the previous confirmation.

Confirm remains tappable and explains unresolved issues: missing or extra terrain/tokens, unknown values, missing Robber, unreviewed content, or unconfirmed orientation. Whole-board confirmation in the Gemini workflow avoids opening all 19 hexes when the user has checked the complete board. A valid inventory is a consistency check, not proof that every tile matches the photo.

After confirmation, the app automatically opens a JSON preview. Choose **Name the file and export**, enter a filename, and use **Export** to open the native iOS share sheet with a real `.json` file. Available sharing destinations depend on the device and installed apps. For direct WROOM transfer, use **Send to board via Bluetooth** on the confirmed JSON preview. Scan for CATAN Board, select SD slot 1–3, and wait for **Saved and verified**. Then select that SD slot on the S3 display and confirm its preview. Both controllers require the matching JSON v1 firmware. AirDrop is not an ESP32 BLE transport. See [BLE integration](../../BLE_INTEGRATION.md) for protocol, wiring, build and test details.

The `board_config_v1` contract contains board identity, revision, layout, orientation, 19 land tiles (`id`, `terrain`, `number`), and the Robber position. Desert number is explicit JSON `null`. Harbor predictions remain in the raw Gemini result; ports, buildings, roads, and gameplay state are not exported. See `BoardSession.export()` in `Sources/Models/Board.swift` for the exact contract.

Traditional CV and Gemini maintain separate local drafts. New imports and recalibration invalidate the previous draft, including its persisted copy. Generation ordering prevents older queued writes from restoring stale results. Cancellation discards late results; a native OpenCV call already running finishes in the background. API keys are not part of drafts or exports.

## Gemini credentials and configuration

Enter your own Google AI Studio key in **MLLM → Gemini**. It stays in memory for the current screen/session. **Check key & refresh models** requests the model catalog without sending a photo; catalog access does not establish generation access or quota. Presets and a custom model ID are available. Only **Send calibrated board to Gemini** uploads the clean, locally calibrated image.

Cloud preprocessing targets 2200 × 2200 and at most 1,536,000 JPEG bytes, reducing quality/resolution within bounded limits when needed. The grid overlay and image metadata are not uploaded. Requests use HTTPS and a credential header, reject redirects, have bounded timeouts, and do not automatically retry billable generations. Error messages do not echo the key or raw provider errors. Invalid responses cannot silently replace a previous board.

**Do not put a real key into Swift, JSON resources, Xcode shared schemes, or CI.** `Resources/GeminiConfig.example.json` contains placeholders for documentation only. Local config files and `.env` files are ignored and are neither loaded nor bundled. No `.env` is needed to build or use this app. There is no CI secret requirement; all network tests are mocked. See [GEMINI_SETUP.md](GEMINI_SETUP.md).

This is a bring-your-own-key project prototype. A broadly distributed product using a shared service credential would need a separately secured backend; a bundled app cannot conceal that credential. [Google's key guidance](https://aistudio.google.com/docs/api-key) explains client-side limitations.

## Source map

| File | Responsibility |
|---|---|
| `Sources/BoardRecognitionApp.swift` | App entry point and independent CV/MLLM stores |
| `Sources/Views/ContentView.swift` | Import, calibration, model setup, recognition, and review workflow |
| `Sources/Views/BoardView.swift` | Hex rendering, tile editor, and image zoom |
| `Sources/Views/CornerHelpView.swift` | Six-corner instructions |
| `Sources/Views/MllmView.swift` | Provider navigation and placeholders |
| `Sources/Views/CatanTheme.swift` | Red/yellow visual theme |
| `Sources/Views/BoardExportView.swift` | JSON preview, filename, and native share sheet |
| `Sources/Models/Board.swift` | Predictions, edits, inventory validation, confirmation, and JSON schema |
| `Sources/Models/BoardStore.swift` | Background work, cancellation, state transitions, persistence coordination |
| `Sources/Models/DraftStorage.swift` | Separate draft files and stale-write protection |
| `Sources/Models/BoardExport.swift` | Safe filename and file export preparation |
| `Sources/Models/BoardTransfer.swift` | Versioned BLE framing, MTU bounds, digest and SD receipt decoding |
| `Sources/Models/BoardBluetooth.swift` | Native BLE discovery, connection, reliable writes, timeout and verified-save acknowledgment |
| `Sources/Views/BoardBluetoothView.swift` | SD slot selection, Bluetooth send progress and S3 loading instructions |
| `Sources/Models/ImagePreparation.swift` | EXIF normalization, resizing, cloud JPEG compression |
| `Sources/Models/PhotoCoordinates.swift` | Image-fit geometry and tap coordinate conversion |
| `Sources/Models/GeminiModels.swift` | Key/model validation, catalog, transport policy, redacted errors |
| `Sources/Models/GeminiService.swift` | Request prompt/schema, HTTP call, response validation and coordinate conversion |
| `Sources/Native/CVBridge.mm` | Validated Swift/Objective-C++ boundary and diagnostic serialization |
| `Sources/Native/CVCore.cpp` | Homography, frame checks, tokens, glyphs, terrain features and classification |
| `Resources/` | Public reference images, appearance profiles, glyph prototypes and dependency licenses |
| `Scripts/` | Reproducible dependency/project setup, tests, and publication checks |
| `Tests/` | Swift contracts, native fixtures, mocked networking, hosted XCTest and UI tests |

Each named CV core function has a short implementation-purpose comment. Build dependencies and audit artifacts live under ignored `Vendor/` and `.build/` folders.

## Tests

No phone, real key, or paid API calls are needed for the contract/network checks:

```bash
mkdir -p .build
python3 Scripts/public_preflight.py
xcrun swiftc -module-cache-path .build/SwiftModuleCache \
  Sources/Models/Board.swift Sources/Models/GeminiService.swift \
  Sources/Models/GeminiModels.swift Sources/Models/BoardExport.swift \
  Sources/Models/PhotoCoordinates.swift Tests/ModelTests.swift -o .build/model_tests
.build/model_tests
bash Scripts/check_gemini.sh
```

For image/native regressions, create a local Python environment (Python 3.11+ with compatible wheels; the audit used the installed project interpreter), install CMake, and run:

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
bash Scripts/setup_native_tests.sh
bash Scripts/run_checks.sh
```

`PYTHON=/path/to/python bash Scripts/run_checks.sh` explicitly selects another interpreter. The public suite uses only committed App fixtures. `check_parity.py` and the exemplar-generation scripts are historical/optional desktop integration tools; they are not required for building or testing this app.

After preparing Simulator dependencies, run hosted and UI tests with Xcode **Product → Test**, or:

```bash
xcodebuild -project BoardRecognition.xcodeproj -scheme BoardRecognition \
  -destination 'platform=iOS Simulator,name=iPhone 18 Pro' \
  -derivedDataPath .build/Tests CODE_SIGNING_ALLOWED=NO test
```

Choose an installed Simulator name on your machine. For an unsigned device build:

```bash
xcodebuild -project BoardRecognition.xcodeproj -scheme BoardRecognition \
  -configuration Release -destination 'generic/platform=iOS' \
  -derivedDataPath .build/Release CODE_SIGNING_ALLOWED=NO build
xcrun swift Scripts/check_app_bundle.swift \
  .build/Release/Build/Products/Release-iphoneos/BoardRecognition.app
```

See [AUDIT_REPORT.md](AUDIT_REPORT.md) for executed checks, scope and remaining limitations. Development fixtures and synthetic lighting variants are regression evidence, not a held-out accuracy benchmark. Similarity thresholds and edition-specific frame artwork can still fail on other boards, glare, shadows, occlusion, or small/blurred tokens.

## Publication and attribution

The release branch is `jackie/ios-companion-app` in both `JackiseY/CATAN-Electronic-Game-System` and `kothariansh/Senior-Design`. Read [PUBLIC_RELEASE.md](PUBLIC_RELEASE.md) before staging. The repository-root workflow `.github/workflows/ios-companion.yml` runs public-source, contract, and mocked-network checks on branch pushes and relevant pull requests. `CI/ios-quality.yml` is its matching source template. GitHub Actions must be enabled for the repository; workflow results are separate from the recorded local audit.

OpenCV and Tinos license texts are included in Resources. Catan and provider names/artwork belong to their respective owners; this is an unofficial educational project. Public repository visibility does not grant a license to third-party branding or imagery. No new project-wide license is asserted here; maintainers should resolve redistribution rights before a broader product release.
