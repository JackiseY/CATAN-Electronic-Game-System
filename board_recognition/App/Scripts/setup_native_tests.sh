#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p Vendor .build
fetch() {
  local target="$1" url="$2" expected="$3"
  if [[ ! -f "$target" ]]; then curl --fail --location --retry 2 "$url" -o "$target"; fi
  local actual
  actual=$(shasum -a 256 "$target" | awk '{print $1}')
  if [[ "$actual" != "$expected" ]]; then echo "Checksum mismatch: $target" >&2; exit 1; fi
}
fetch Vendor/opencv-4.12.0.tar.gz https://github.com/opencv/opencv/archive/refs/tags/4.12.0.tar.gz 44c106d5bb47efec04e531fd93008b3fcd1d27138985c5baf4eafac0e1ec9e9d
fetch Vendor/Tinos-Regular.ttf https://raw.githubusercontent.com/google/fonts/main/ofl/tinos/Tinos-Regular.ttf 60a0e8ef0c04dd5dd69ffe91025fa2ae5836cbd35600a82ba031977557e2cb61
fetch Vendor/Tinos-Bold.ttf https://raw.githubusercontent.com/google/fonts/main/ofl/tinos/Tinos-Bold.ttf 393269dbab8899f938db19783eca5eac92eb431f7ae0ab45b8349ca895f1a06b
if [[ ! -d Vendor/opencv-4.12.0 ]]; then tar -xzf Vendor/opencv-4.12.0.tar.gz -C Vendor; fi
cmake -S Vendor/opencv-4.12.0 -B .build/opencv-mac -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_LIST=core,imgproc,imgcodecs,features2d,calib3d -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF \
  -DBUILD_EXAMPLES=OFF -DBUILD_opencv_apps=OFF -DBUILD_SHARED_LIBS=OFF -DWITH_IPP=OFF \
  -DWITH_OPENCL=OFF -DWITH_FFMPEG=OFF -DWITH_AVFOUNDATION=OFF -DWITH_ITT=OFF \
  -DBUILD_JPEG=ON -DBUILD_PNG=ON -DBUILD_ZLIB=ON -DBUILD_TIFF=OFF -DWITH_TIFF=OFF \
  -DWITH_OPENEXR=OFF -DWITH_WEBP=OFF -DWITH_JASPER=OFF -DWITH_OPENJPEG=OFF -DOPENCV_ENABLE_NONFREE=OFF
cmake --build .build/opencv-mac -j 6
Scripts/build_native_tests.sh
