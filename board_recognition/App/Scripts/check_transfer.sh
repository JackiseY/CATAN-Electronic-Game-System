#!/usr/bin/env bash
# Run the existing portable BLE protocol XCTest cases without a simulator/radio.
set -euo pipefail
cd "$(dirname "$0")/.."
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/catan-transfer-tests.XXXXXX")"
trap 'rm -rf "$test_dir"' EXIT
sed '/@testable import BoardRecognition/d' Tests/iOS/BoardTransferTests.swift > "$test_dir/BoardTransferTests.swift"
cat > "$test_dir/main.swift" <<'SWIFT'
import XCTest
let suite = XCTestSuite(forTestCaseClass: BoardTransferTests.self)
suite.run()
guard let result = suite.testRun, result.executionCount == 3, result.totalFailureCount == 0 else {
    fatalError("BLE transfer XCTest cases failed or were not discovered")
}
SWIFT
test_frameworks="$(xcrun --sdk macosx --show-sdk-platform-path)/Developer/Library/Frameworks"
test_libraries="$(xcrun --sdk macosx --show-sdk-platform-path)/Developer/usr/lib"
xcrun swiftc -I "$test_libraries" -L "$test_libraries" -Xlinker -rpath -Xlinker "$test_libraries" -F "$test_frameworks" -Xlinker -rpath -Xlinker "$test_frameworks" -module-cache-path "$test_dir/module-cache" \
  Sources/Models/Board.swift Sources/Models/BoardTransfer.swift "$test_dir/BoardTransferTests.swift" \
  "$test_dir/main.swift" -o "$test_dir/transfer-tests"
"$test_dir/transfer-tests"
