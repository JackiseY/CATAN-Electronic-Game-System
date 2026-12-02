#!/usr/bin/env bash
# SwiftPM runs the existing XCTest cases with the selected Xcode test runtime.
# Only temporary copies are compiled; no app project, simulator or radio is used.
set -euo pipefail
cd "$(dirname "$0")/.."
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/catan-transfer-tests.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
mkdir -p "$test_dir/Sources/BoardRecognition" "$test_dir/Tests/BoardRecognitionTests"
cp Sources/Models/Board.swift Sources/Models/BoardTransfer.swift "$test_dir/Sources/BoardRecognition/"
cp Tests/iOS/BoardTransferTests.swift "$test_dir/Tests/BoardRecognitionTests/"
cat > "$test_dir/Package.swift" <<'SWIFT'
// swift-tools-version: 5.9
import PackageDescription
let package = Package(
    name: "BoardTransferChecks",
    platforms: [.macOS(.v13)],
    targets: [
        .target(name: "BoardRecognition"),
        .testTarget(name: "BoardRecognitionTests", dependencies: ["BoardRecognition"])
    ]
)
SWIFT
xcrun swift test --package-path "$test_dir" --scratch-path "$test_dir/.build"
