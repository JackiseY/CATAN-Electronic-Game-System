# Complete system integration

The current release contains both firmwares, the iOS app, desktop CV, shared fixtures and tests. Start with the [root README](README.md) for clone/build/flash instructions and the tested toolchain/configuration.

- [BLE JSON transfer, SD persistence, UART wiring and fixed NFC cards](BLE_INTEGRATION.md)
- [Game rules, harbors, scoring, victory, Exit and Resume](GAME_RULES.md)
- [iPhone installation and recognition](board_recognition/App/README.md)
- [Desktop Python recognition](board_recognition/README.md)
- [Publication validation](RELEASE_VALIDATION.md)

The historical `integration_completed` baseline used a packed 20-byte BLE board payload and transient card registration. The current app/firmware use the versioned full-JSON protocol and persistent four-card identities; build and install matching release components. Do not combine an old browser uploader or old firmware binary with this release.
