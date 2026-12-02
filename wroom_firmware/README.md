# CATAN ESP32-WROOM firmware

This target handles BLE JSON transfer, recoverable microSD board slots/checkpoints, PN532 I2C scanning, queued DAC audio and the UART link to the S3 game UI. It is separate from the ESP32-S3 display target.

Build both matching targets from the repository root with `bash tools/build-release.sh` after activating ESP-IDF v6.1. For this board, flash from this directory with `idf.py -B build/release-wroom -p WROOM_PORT -b 115200 flash`. The release configuration is `../configs/sdkconfig.wroom` (ESP32, 4 MB flash, NimBLE enabled).

See the [root README](../README.md) for reproduction and wiring, and [BLE_INTEGRATION.md](../BLE_INTEGRATION.md) for packet formats, SD recovery, fixed physical card setup and troubleshooting. Preserve the existing SD files and avoid erasing the other board's NVS identity registry.
