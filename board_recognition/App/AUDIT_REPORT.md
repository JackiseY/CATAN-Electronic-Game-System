# iOS code and public-release audit

Date: December 1, 2026. Scope: `board_recognition/App` only.

This records the completed pre-publication audit. The owner subsequently approved publishing the reviewed source to matching branches in both repositories; see PUBLIC_RELEASE.md for that publication procedure. Statements below about pending approval and inactive CI describe the audit checkpoint.

## Outcome

The reviewed app builds for iPhone, passes the executed offline/model/native/Simulator checks, and has a reviewable public-source allowlist. The requested fork branch exists at the fork's existing main commit; **no local App code has been committed or uploaded**. Publication remains subject to the owner's review and later instruction.

This audit found and fixed specific defects. Passing these checks does not establish that all possible logic, security, device, and recognition failures have been eliminated. Live Gemini account behavior, renewed real-device signing, and broad held-out recognition accuracy were not tested in this run.

## Findings and changes

| Finding | Previous behavior | Resolution and evidence |
|---|---|---|
| High: private config could enter an app binary | Git ignored `GeminiConfig.local.json`, but the generator copied all resource children and runtime settings loaded its key. | Runtime settings now start with an empty key. Explicit resource and glyph allowlists exclude local config. Setup no longer creates a bundled key file. Clean Debug/Release bundles were checked; hosted tests verify no local config and no preloaded credential. |
| Medium: invalidated board could return after restart | New imports and failed recalibration cleared in-memory state but could leave a previous draft on disk. | Generation-aware deletion invalidates persisted drafts and rejects older queued saves. Storage tests cover stale writes/deletes; hosted tests cover restart after import and failed calibration. |
| Medium: malformed native resources could crash | JSON arrays/types were indexed without structural checks; Objective-C exceptions bypassed the C++ error catch. | Validate dictionary/array shapes, numeric vector lengths and finiteness, terrain names, template paths/numbers/coverage and manual coordinates before indexing. Empty image buffers are rejected before pointer arithmetic. Hosted tests submit malformed resources and verify Swift receives errors. |
| Medium: credential header followed default redirect policy | The request transport had no explicit redirect restriction. | A dedicated URLSession delegate refuses redirects. Mock checks exercise the refusal callback. Response envelopes over 4 MiB are rejected before decoding. Errors remain redacted; no automatic billable retries are added. |
| Reproducibility: tests depended on desktop state | The test runner assumed a sibling `.venv` and original photo folders; old parity checks asserted obsolete desktop hashes. | The public suite uses committed App fixtures and an explicit interpreter choice. Dependency versions are recorded. Historical parity is optional and no longer freezes unrelated desktop files. An App-only public-source copy passed the suite. |
| Maintainability: missing CV function explanations | Several calibration/classification helpers lacked concise descriptions. | Added purpose comments for all 18 named CVCore functions, bridge helpers/entry points, and CV preprocessing/service methods. CVCore executable logic is unchanged after removing comments/whitespace. |
| Publication hygiene | Generated Xcode signing settings, developer artifacts and historical documents could be staged with a broad add. | Expanded local ignore rules; added a strict public allowlist, SHA-256 manifest and credential-pattern preflight. Generated projects are excluded and reproducible. A clean generated project had no developer Team setting. |

Stale asynchronous storage errors are also suppressed when they belong to an older generation. Release-only unreachable UI-test setup warnings were removed. The remaining build warning concerns skipped AppIntents metadata extraction because the app has no AppIntents dependency; the build succeeds.

## Executed verification

| Check | Result |
|---|---|
| Board/model/Gemini contract executable | 110 checks passed |
| Mocked Gemini networking and transport policy | 39 checks passed; no real key or API request |
| Draft storage | Save/restore, independent engine drafts, corrupt data, stale save and stale clear checks passed |
| Image preparation | Invalid input, EXIF orientation, JPEG preservation, 4096-pixel normalization and bounded cloud JPEG checks passed |
| Manual geometry | Canonical grid accepted; translated grid and edge-midpoint selection rejected |
| Hosted Simulator XCTest | 16 tests, 0 failures; repeated from the final public-source copy with 16/16 passing |
| Simulator UI XCTest | 11 tests, 0 failures: model navigation/selection, calibration, manual help/taps, review/zoom, number correction, Robber whole-board confirmation, filename/share, appearance and large text |
| Unsigned iPhone Release build | Passed from working source and from the isolated public-source copy |
| Public resource/bundle checks | Required images, profiles and 20 number templates present; no private config/environment files packaged |
| Publication preflight | Public file allowlist and common credential-pattern scan passed; synthetic credential and symlink rejection verified without printing values |
| Public images | No GPS EXIF field found in the reference, sample or six test JPEGs |
| Scope integrity | SHA-256 checks confirmed 27 desktop Python/config/test files unchanged; no desktop/firmware edits performed |

The independent public copy contained only allowlisted source/resources/docs/tests. It reused existing third-party OpenCV dependency/build caches and the installed test Python interpreter; it did not reuse an adjacent desktop source tree or a local key file. This validates source completeness, not a fresh network download on every supported host. GitHub Actions has not run: `CI/ios-quality.yml` is an inactive template until installed at repository root during the approved publication step.

Local evidence (ignored, not intended for publication):

- `.build/audit-2026-12-01/core-checks.log` and `public-core-checks.log`
- `.build/audit-2026-12-01/network-final.log`
- `.build/audit-2026-12-01/HostedTests.xcresult` and `PublicHostedTests.xcresult`
- `.build/audit-2026-12-01/UITests.xcresult`
- `.build/audit-2026-12-01/public-release-build.log` and `bundle-check.log`
- `.build/audit-2026-12-01/review.diff`
- `.build/publication-manifest.json`

## Recognition regression and remaining limitations

These are development labels, not independently approved held-out ground truth. Nine synthetic variants share the number5 layout, so pooled results are not a general accuracy estimate.

| Input | Terrain matching labels | Correct visible numbers | Wrong accepted numbers |
|---|---:|---:|---:|
| number5 | 19/19 | 18/18 | 0 |
| Dim | 19/19 | 18/18 | 0 |
| Bright | 19/19 | 18/18 | 0 |
| Warm color cast | 19/19 | 18/18 | 0 |
| Cool color cast | 19/19 | 16/18 | 0 |
| Shadow | 19/19 | 17/18 | 0 |
| 1600-pixel version | 19/19 | 18/18 | 0 |
| 1000-pixel version | 19/19 | 16/18 | 0 |
| Blur | 18/19 | 14/18 | 0 |
| JPEG quality 55 | 19/19 | 18/18 | 0 |

In the blur case, `r3c2` is classified as Desert instead of Fields. Unknown digits remain unresolved for human correction. Across these correlated cases, 189/190 terrain entries matched and 171/180 visible numbers were accepted correctly; no wrong digit was accepted. The audit did not tune thresholds against these test labels or replace the existing recognition algorithm.

Frame matching and appearance profiles are specific to this board edition. Geometry coverage does not guarantee harbor semantics or visibility under occlusion. Inventory validation cannot detect all tile swaps. CV possible-occlusion flags are not reliable automatic Robber identity. These are reasons to retain the review/confirmation workflow.

## Credentials, export and device status

Only user-entered session keys are supported. Neither source publication nor `.gitignore` can make an embedded shared key secret; broader distribution with a shared account would require backend credential handling. This audit did not read the owner's actual key, call the live provider, or establish whether earlier local installations were shared. Old binaries/build caches were not published or deleted.

The app exports an actual JSON file via the native share sheet. Direct BLE transfer to ESP32 is still absent. Ports remain outside the land-board export contract. ChatGPT/Claude are still placeholders. No feature completion is claimed for those areas.

The previous iPhone installation expired under Personal Team provisioning. Apple documents a seven-day profile lifetime and the need to rebuild/reinstall. This run produced unsigned build/test artifacts and did not renew or install a phone signature. The updated app should be smoke-tested on the real phone before calling it a new device-tested release. [Apple account reference](https://developer.apple.com/help/account/basics/about-your-developer-account/).

## Fork and publication status

Verified fork: `JackiseY/CATAN-Electronic-Game-System`; parent/source: `kothariansh/Senior-Design`. New branch: `jackie/ios-companion-app`, initially at `f9ba7febda36801c99c0874365b3cf81d928e1c4`. The connector's branch write returned 403, so the requested branch was created through the existing SSH connection. No App files were part of that operation.

The existing local `origin` still points to the teammate repository. A later approved push must explicitly target the owner's fork. Teammates can view/fetch the fork branch whenever they choose; their local clones and upstream do not update automatically. An upstream pull request and merge are the normal integration route. See PUBLIC_RELEASE.md for the scoped publication sequence.

No new repository-wide license was assigned. Existing project history and unrelated firmware were outside the credential/source audit. Catan/provider artwork and test-photo redistribution rights should be resolved by the project maintainers before broader distribution.
