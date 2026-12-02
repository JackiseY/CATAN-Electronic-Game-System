# Run in iPhone Simulator

The project now uses an XCFramework containing separate arm64 iPhone and arm64 iOS Simulator libraries. The Simulator library and updated project are already prepared on this computer. Both the arm64 Simulator build and the iPhone device build have passed compile/link checks. iOS 27.0 is now installed here, and the app has been installed and launched on the iPhone 18 Pro Simulator; its home screen has been visually verified. All dependency preparation stays under `App`; the original desktop CV files remain unchanged.

1. In Xcode, choose **Xcode → Settings → Components**. Download an available **iOS Simulator runtime** compatible with this Xcode installation. The iOS SDK alone is not a Simulator runtime. Apple's instructions are at [Downloading and installing additional Xcode components](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components).
2. Reopen `BoardRecognition.xcodeproj` if Xcode has not picked up the dependency update. Keep **BoardRecognition** selected as the scheme.
3. In the destination selector beside the Run button, choose an actual **iPhone Simulator**. A generic destination such as **Any iOS Device** or **Any iOS Simulator Device** can compile but cannot launch the app.
4. If no iPhone Simulator appears after the runtime is installed, open Xcode's **Device Hub** (called **Devices and Simulators** in some versions), add a simulator, and select the installed iOS runtime and an iPhone device type.
5. Press **Command-R** or the Run triangle. A Simulator build does not require a personal signing team. First launch can take longer while the simulated device boots.
6. In the app, select **Traditional CV → Sample → Run CV**. The sample is bundled, so no photo import is required for the first check. Review the Grid/Terrain previews, tap hexes to edit, and confirm the board after resolving the listed issues.

To try your own photograph, drag an image from Finder into the running iPhone Simulator to add it to its photo library, then use **Photos** in the app. Gemini is separate: enter your own API key and explicitly choose **Send photo to Gemini**; traditional CV needs no API key.

## Reproduce Simulator dependency setup

For a fresh checkout on an Apple Silicon Mac with Xcode and CMake:

```bash
# Run from board_recognition/App
bash Scripts/setup_simulator.sh
```

This verifies the OpenCV source/archive checksums, builds the required OpenCV modules for `iphonesimulator/arm64`, packages the device and Simulator slices, and regenerates the project while retaining signing settings. It does not download/install Apple's Simulator runtime. Generated dependencies and build outputs are ignored by Git.

For a compile-only check without a runtime:

```bash
xcodebuild -project BoardRecognition.xcodeproj -scheme BoardRecognition \
  -sdk iphonesimulator -destination 'generic/platform=iOS Simulator' \
  -configuration Debug -derivedDataPath .build/SimulatorDerivedData \
  CODE_SIGNING_ALLOWED=NO build
```

The added Simulator library targets Apple Silicon (`arm64`), not Intel (`x86_64`). Actual iPhone memory use and performance must still be measured on a physical device.

## Run crash regression tests

Select the BoardRecognition scheme and an iPhone Simulator, then press **Command-U**. The hosted tests use the original `Tests/iOS/Fixtures/number5.jpg` with reference disabled, verify frame recovery, safe error handling, and the bundled sample. UI tests exercise MLLM navigation, the manual guide and tile review. Tests do not submit images to Gemini or save a replacement draft.

From Terminal, use the selected Simulator's name or UDID:

```bash
xcodebuild -project BoardRecognition.xcodeproj -scheme BoardRecognition \
  -destination 'platform=iOS Simulator,name=iPhone 18 Pro' \
  -derivedDataPath .build/SimulatorDerivedData -parallel-testing-enabled NO test
```

Number5 now passes frame-only calibration with full-board reference disabled. Missing harbor/land fixtures must leave the app open with the imported photo available and show a complete-image warning. A new board arrangement should keep **Use board reference** off; use a complete-frame photograph or six valid visible manual corners if automatic calibration cannot find them reliably.
