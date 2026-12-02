#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .build
python="${PYTHON:-.venv/bin/python}"
if ! "$python" -c 'import cv2, numpy, PIL' >/dev/null 2>&1; then
  echo 'Create App/.venv and install requirements-dev.txt, or set PYTHON to a test interpreter.' >&2
  exit 1
fi
compiler=(xcrun swiftc -module-cache-path .build/SwiftModuleCache)
"${compiler[@]}" Sources/Models/Board.swift Sources/Models/GeminiService.swift Sources/Models/GeminiModels.swift Sources/Models/BoardExport.swift Sources/Models/PhotoCoordinates.swift Tests/ModelTests.swift -o .build/model_tests
.build/model_tests
if [[ ! -x .build/native_runner ]]; then echo 'Run Scripts/setup_native_tests.sh for the native image checks.' >&2; exit 1; fi
bash Scripts/build_native_tests.sh
.build/native_runner Resources/sample_board.jpeg Resources/reference_board.jpeg .build/native-sample
"${compiler[@]}" Sources/Models/Board.swift Sources/Models/DraftStorage.swift Tests/StorageTests.swift -o .build/storage_tests
.build/storage_tests
PYTHONDONTWRITEBYTECODE=1 "$python" -B - <<'PY'
from PIL import Image
image=Image.new('RGB',(300,200),'white')
exif=image.getexif(); exif[274]=6
image.save('.build/orientation6.jpeg',exif=exif)
Image.new('RGB',(5000,1000),'white').save('.build/large.png')
PY
"${compiler[@]}" Sources/Models/Board.swift Sources/Models/ImagePreparation.swift Tests/ImageTests.swift -o .build/image_tests
.build/image_tests
python3 Scripts/public_preflight.py
python3 Scripts/test_public_preflight.py

PYTHONDONTWRITEBYTECODE=1 "$python" -B Scripts/check_manual_geometry.py

PYTHONDONTWRITEBYTECODE=1 "$python" -B Scripts/check_recognition_robustness.py

bash Scripts/check_gemini.sh

# Reuse portable BLE XCTest cases without opening a radio.
bash Scripts/check_transfer.sh
