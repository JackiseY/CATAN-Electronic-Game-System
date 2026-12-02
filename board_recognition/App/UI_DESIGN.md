# Catan interface design

The application uses the supplied logo.jpeg without changing its artwork. The installed display name is Catan; the Xcode target and bundle identifier remain unchanged so existing app data and signing choices stay compatible.

## Navigation

- Traditional CV: import, calibrate, review, confirm, automatic JSON preview, name file, system share sheet.
- MLLM: provider selection, then provider-specific controls.
- Gemini: API key, current model catalog or manual model ID, image import, explicit Send, review and export.
- ChatGPT and Claude: clearly marked placeholders with no API calls or photo uploads.
- Manual corners: an accessible information button next to the control and inside the editor opens a short illustrated guide.

## Visual system

CatanTheme.swift centralizes a deep red brand color, gold emphasis, and an adaptive cream/dark background. White text appears on the red hero; ordinary content uses system foreground/background colors. Gold is used for borders, badges and the calibration diagram, not small text on white. Terrain colors remain meaningful in the board editor. Red and yellow branding must not replace terrain categories.

Cards separate import, calibration, and review. Controls use system button styles and navigation conventions. The board shows ID, terrain, number, pips and optional Robber badge; an orange outline and accessible review status indicate unreviewed tiles. Dense hex labels use compact type; the tile editor exposes readable details and a photograph crop. All scroll screens leave space for the floating system tab bar.

## States and recovery

Import and CV work disable conflicting actions and expose Cancel. Errors retain the photo and appear in an alert. Wrong-board and incomplete-image messages differ. Successful cropped-frame recovery includes a warning in calibration diagnostics. Predictions remain separate from manual edits; every edit invalidates confirmation. Gemini's model list is fetched only on explicit request and never uploads a photo.

## Verification scope

XCTest covers provider navigation, placeholder screens, missing-key handling, manual help, sample recognition, tile review and undo. Screenshot review covers home, provider list, Gemini settings, guide, board and tile editor. Large-text navigation and dark appearance are included. Physical-device image import, performance, live Gemini account access and BLE remain separate verification steps.

## Correction and export controls

Numbers use an always-available button grid, with a selected-state highlight, accessible labels and 44-point targets. Misclassified Desert tiles do not hide the controls. Conflicting terrain/number selections show an explanation and disable Save until corrected.

The confirmation sheet displays a read-only, selectable JSON snapshot and a persistent Name the file and export button. The naming page exposes Back and Export. Export presents UIActivityViewController with a file URL. Canceling the share sheet returns to naming and does not alter confirmation.

Manual corner markers use one aspect-fit coordinate map for rendering and input. A connected outline and a small red target identify each exact tap, with numbered labels above the targets. The manual calibration title uses inline style to leave more room for the photograph.

## Confirmation feedback and provider marks

Confirm board remains available for an unconfirmed draft even when validation issues exist. Tapping it presents Please correct the board with separate Terrain error / Token error messages, listing Extra and Missing counts and tile IDs when a value is missing or invalid. Choose again dismisses the alert so the user can correct the draft. Invalid revisions still cannot be confirmed or exported. These checks validate the standard-board inventory, not correspondence with a photograph; balanced swaps require human review.

ChatGPT now uses the official OpenAI Blossom (black in light appearance, white in dark appearance); Claude uses the official clay-colored Claude Spark. Gemini retains the existing system sparkles symbol. Asset provenance is recorded in PROVIDER_ASSETS.md. Placeholder status and provider behavior remain unchanged.

The export view uses the native UIActivityViewController and does not exclude system activities. The Simulator may offer only Copy / Save to Files and few or no app extensions; available destinations on an iPhone are supplied by iOS. AirDrop availability and real device-to-device delivery must be checked on hardware.

Validation: 101 model/API/file/coordinate checks passed. The Simulator UI regression deliberately creates token and terrain count errors, taps the still-enabled Confirm board button, checks Extra/Missing messages, corrects both errors, and completes JSON preview/naming/system sharing. Provider navigation and placeholder-key handling passed with the official logo assets. No live provider request or AirDrop delivery was performed.
