# Public release preparation

Status: the owner reviewed the audit and approved publication to both repositories on December 1, 2026.

## Destination and fork relationship

- Fork: https://github.com/JackiseY/CATAN-Electronic-Game-System
- Branch in both repositories: `jackie/ios-companion-app`
- Upstream: https://github.com/kothariansh/Senior-Design
- Initial branch base: `f9ba7febda36801c99c0874365b3cf81d928e1c4` (fork `main`, checked December 1, 2026).

The fork branch was initially created at an existing remote commit. Publication uses an isolated checkout, adds only the reviewed App files and its repository-root CI workflow, and pushes the same new commit to both explicitly named repositories. The original development checkout remains on its previous branch and its original remote is unchanged.

Pushing to the fork alone does not update upstream. This release explicitly pushes the same commit to the matching branch in both repositories. It does not change either main branch or automatically update teammates' local clones. To integrate, open a pull request from the fork branch into the agreed upstream branch, then have maintainers review and merge it. GitHub's Sync fork operation brings upstream changes into the fork. See [GitHub's fork pull request guide](https://docs.github.com/en/pull-requests/how-tos/create-pull-requests/creating-a-pull-request-from-a-fork).

## Reviewable publication boundary

Run `python3 Scripts/public_preflight.py`. It writes `.build/publication-manifest.json`, listing allowed App source/resource/test/document paths and their SHA-256 hashes. The script does not stage, commit, upload, or print credential values. Pattern scanning can detect common credentials but cannot prove the absence of every possible secret; review the actual staged diff before publishing.

Only the allowlisted App files should be copied/staged into a checkout based on the new branch. Leave desktop Python, firmware, other current-branch changes, and unrelated untracked files untouched. Do not use `git add .` at the existing repository root.

Excluded from publication:

- `Resources/GeminiConfig.local.json`, other local configs, `.env*`, private certificates/profiles, and user-specific Xcode data.
- The generated `BoardRecognition.xcodeproj`, which may retain a developer's signing team and bundle identifier. Regenerate it using the public setup script.
- `Vendor/`, `.build/`, DerivedData, app binaries, IPA archives, saved drafts, logs, and audit screenshots.
- Office planning documents, temporary Office files, original logo working files, and historical generated result JSON.

The resource generator uses an explicit allowlist plus manifest-listed glyphs. Existing local key files are left on the owner's machine and ignored, but no longer loaded or packaged. A clean build directory is needed when checking an older build: removing a resource from the build phase does not establish that every old installed artifact was purged.

## CI and configuration

`CI/ios-quality.yml` is the source template for the installed repository-root `.github/workflows/ios-companion.yml`. It has read-only repository permission, a pinned checkout action, and runs public-source, board-contract and mocked-network checks without any API secret. GitHub Actions must be enabled in each repository. Full native/Simulator checks are documented separately in README.md; they are not part of this lightweight workflow.

No runtime `.env` is required or read. Enter the user's Gemini key in the app. `GeminiConfig.example.json` is placeholder documentation, not a credential-loading mechanism. Never add a shared developer key as a CI environment variable for these tests.

## Publication procedure

1. Confirm the target branch still has the reviewed base; do not force-push over teammate changes.
2. Prepare an isolated checkout of that branch and copy only the manifest-listed App files; install the CI template at its repository-root location.
3. Regenerate/build/test from the clean public contents. Inspect staged names and diffs and run credential checks against staged content and any commits being introduced.
4. Commit with an English description, then push the identical commit explicitly to `jackie/ios-companion-app` in both repositories. Use normal fast-forward pushes, never force-push over teammate changes.
5. Verify matching remote commit SHAs, the README, and available CI results. Create a PR into the agreed integration/main branch only when requested; branch publication alone does not merge the app into main.

## Sharing older installations

A Personal Team provisioning expiration is resolved by rebuilding/reinstalling with Xcode. The audit's unsigned build is a compilation artifact, not an installable renewed signature. The owner should re-run the updated app on the actual iPhone before calling this a new device-tested release.
