#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
# All dependencies and build products stay inside App. This does not install a runtime.
bash Scripts/setup_dependencies.sh
archive=Vendor/opencv-4.12.0.tar.gz
expected=44c106d5bb47efec04e531fd93008b3fcd1d27138985c5baf4eafac0e1ec9e9d
if [[ ! -f "$archive" ]]; then
  curl --fail --location --retry 2 https://github.com/opencv/opencv/archive/refs/tags/4.12.0.tar.gz -o "$archive"
fi
actual=$(shasum -a 256 "$archive" | awk '{print $1}')
if [[ "$actual" != "$expected" ]]; then echo 'OpenCV source checksum mismatch.' >&2; exit 1; fi
if [[ ! -d Vendor/opencv-4.12.0 ]]; then tar -xzf "$archive" -C Vendor; fi
cmake -S Vendor/opencv-4.12.0 -B .build/opencv-ios-sim \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_SYSTEM_PROCESSOR=arm64 \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0 \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DBUILD_LIST=core,imgproc,imgcodecs,features2d,calib3d -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF \
  -DBUILD_EXAMPLES=OFF -DBUILD_opencv_apps=OFF -DBUILD_SHARED_LIBS=OFF -DBUILD_opencv_objc=OFF \
  -DWITH_IPP=OFF -DWITH_OPENCL=OFF -DWITH_FFMPEG=OFF -DWITH_AVFOUNDATION=OFF -DWITH_ITT=OFF \
  -DWITH_CAP_IOS=OFF -DBUILD_JPEG=ON -DBUILD_PNG=ON -DBUILD_ZLIB=ON -DBUILD_TIFF=OFF -DWITH_TIFF=OFF \
  -DWITH_OPENEXR=OFF -DWITH_WEBP=OFF -DWITH_JASPER=OFF -DWITH_OPENJPEG=OFF -DOPENCV_ENABLE_NONFREE=OFF
cmake --build .build/opencv-ios-sim -j 6
python3 Scripts/package_simulator_framework.py
python3 Scripts/generate_project.py
printf '%s\n' 'Simulator dependency ready. Install an iOS runtime in Xcode Settings > Components, select an iPhone Simulator, and Run.'
