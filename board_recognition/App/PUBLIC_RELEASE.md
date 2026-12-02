# Complete public release

The owner approved publishing the complete tested system on December 2, 2026 to `main` and `jackie/ios-companion-app` in both repositories:

- https://github.com/JackiseY/CATAN-Electronic-Game-System
- https://github.com/kothariansh/Senior-Design

This supersedes the December 1 App-only publication boundary. Both target branches now carry the matching iOS, desktop and firmware source, resources, configuration and tests. The release tree is taken from the tested local implementation; old main contents are not merged over it. Existing branch history is retained, and ordinary fast-forward pushes publish the same commit to both repositories. Future fork changes do not automatically reach upstream or teammates' clones.

## Credential and artifact boundary

Run `python3 Scripts/public_preflight.py` and `python3 Scripts/test_public_preflight.py` for the App checks, and `python3 tools/check-publication.py` from the repository root after staging the complete release. Pattern checks are an additional safeguard; inspect the staged file list and diff as well.

Exclude `.env` and local credential files, signing certificates/profiles, generated Xcode projects and userdata, downloaded frameworks, DerivedData, caches and app binaries. `GeminiConfig.example.json` contains placeholders only. Keys are supplied in the App at runtime and are neither loaded from this example nor bundled. No real Gemini key is used by CI.

All public App sources, required images/templates, license notices, test fixtures and setup scripts are included. Historical audit documents describe the version and scope at their date. Use the current [root README](../../README.md), [game rules](../../GAME_RULES.md) and [BLE integration](../../BLE_INTEGRATION.md) for complete system behavior.

## Reproduce and verify

Clone either main or the iOS branch, run `Scripts/setup_dependencies.sh`, select your own signing team and bundle identifier in Xcode, and build/install. See [README.md](README.md) for full native/model/network/Simulator checks. Personal Team signatures expire independently of the source release; reinstall through Xcode when necessary.

The repository-root iOS workflow and `CI/ios-quality.yml` template match and run credential/contract/mocked-network checks without API access. Firmware CI independently builds both targets and exercises the host regression suites. Remote CI results are separate from local and physical acceptance.
