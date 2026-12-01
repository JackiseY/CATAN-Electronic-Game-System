#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
includes=(-ISources/Native -I.build/opencv-mac)
for module in core imgproc imgcodecs features2d calib3d flann; do includes+=("-IVendor/opencv-4.12.0/modules/$module/include"); done
libraries=()
for file in .build/opencv-mac/lib/*.a .build/opencv-mac/3rdparty/lib/*.a; do libraries+=("$file"); done
xcrun clang++ -std=c++17 -O2 -fobjc-arc "${includes[@]}" Sources/Native/CVCore.cpp Tests/NativeRunner.mm \
  "${libraries[@]}" -framework Foundation -framework Accelerate -framework OpenCL -framework Cocoa \
  -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework ImageIO -framework CoreGraphics \
  -lz -o .build/native_runner
