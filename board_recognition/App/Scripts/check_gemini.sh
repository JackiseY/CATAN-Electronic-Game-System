#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .build/gemini
xcrun swiftc -module-cache-path .build/SwiftModuleCache \
  Sources/Models/Board.swift Sources/Models/GeminiService.swift Sources/Models/GeminiModels.swift \
  Tests/GeminiNetworkTests.swift -o .build/gemini/network_tests
.build/gemini/network_tests
