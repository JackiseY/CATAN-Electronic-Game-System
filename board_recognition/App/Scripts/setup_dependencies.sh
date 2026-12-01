#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Vendor .build
archive=Vendor/opencv-4.12.0-ios-framework.zip
expected=86b42c9f141cd9169b91be2fc380b0e556a88a95c98ccc8e7aef8349ab74cf70
if [[ ! -f "$archive" ]]; then
  curl --fail --location --retry 2 https://github.com/opencv/opencv/releases/download/4.12.0/opencv-4.12.0-ios-framework.zip -o "$archive"
fi
actual=$(shasum -a 256 "$archive" | awk '{print $1}')
if [[ "$actual" != "$expected" ]]; then
  echo "OpenCV archive checksum mismatch. Remove the incomplete archive and retry." >&2
  exit 1
fi
if [[ ! -f Vendor/opencv2.framework/opencv2 ]]; then unzip -q "$archive" -d Vendor; fi
python3 Scripts/generate_project.py
printf '%s\n' 'Dependencies ready. Open BoardRecognition.xcodeproj; select your signing team and an iPhone.'
